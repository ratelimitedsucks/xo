#include "sysinfo.h"
#include "util.h"
#include <windows.h>

extern "C" NTSYSAPI LONG NTAPI RtlGetVersion(PRTL_OSVERSIONINFOW);
#pragma comment(lib, "ntdll.lib")

namespace xo
{
    static std::string ReadSz(HKEY key, const wchar_t* name)
    {
        wchar_t buf[256]; DWORD sz = sizeof(buf), type = 0;
        if (RegQueryValueExW(key, name, nullptr, &type, (BYTE*)buf, &sz) != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ)) return {};
        return U(std::wstring(buf, wcsnlen(buf, sz / sizeof(wchar_t))));
    }

    static SysInfo Compute()
    {
        SysInfo s;
        RTL_OSVERSIONINFOW vi{ sizeof(vi) };
        if (RtlGetVersion(&vi) == 0) s.build = vi.dwBuildNumber;
        HKEY k = nullptr;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", 0, KEY_READ | KEY_WOW64_64KEY, &k) == ERROR_SUCCESS)
        {
            s.product = ReadSz(k, L"ProductName");
            s.displayVersion = ReadSz(k, L"DisplayVersion");
            DWORD ubr = 0, sz = sizeof(ubr);
            if (RegQueryValueExW(k, L"UBR", nullptr, nullptr, (BYTE*)&ubr, &sz) == ERROR_SUCCESS) s.ubr = ubr;
            RegCloseKey(k);
        }
        s.win11 = s.build >= 22000;
        // ProductName still says "Windows 10" on Windows 11.
        if (s.win11)
        {
            size_t p = s.product.find("Windows 10");
            if (p != std::string::npos) s.product.replace(p, 10, "Windows 11");
        }
        if (s.product.empty()) s.product = s.win11 ? "Windows 11" : "Windows";
        wchar_t name[MAX_COMPUTERNAME_LENGTH + 1]; DWORD n = MAX_COMPUTERNAME_LENGTH + 1;
        if (GetComputerNameW(name, &n)) s.computer = U(std::wstring(name, n));
        s.elevated = IsElevated();
        if (s.elevated)
        {
            // Over-the-shoulder elevation: compare our user with the owner of the desktop shell.
            HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
            DWORD pid = 0;
            if (tray) GetWindowThreadProcessId(tray, &pid);
            HANDLE proc = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : nullptr;
            HANDLE shellTok = nullptr, myTok = nullptr;
            if (proc && OpenProcessToken(proc, TOKEN_QUERY, &shellTok) && OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &myTok))
            {
                BYTE a[256], b[256]; DWORD sa = 0, sb = 0;
                if (GetTokenInformation(shellTok, TokenUser, a, sizeof(a), &sa) && GetTokenInformation(myTok, TokenUser, b, sizeof(b), &sb))
                    s.otherAccount = !EqualSid(((TOKEN_USER*)a)->User.Sid, ((TOKEN_USER*)b)->User.Sid);
            }
            if (shellTok) CloseHandle(shellTok);
            if (myTok) CloseHandle(myTok);
            if (proc) CloseHandle(proc);
        }
        return s;
    }

    const SysInfo& Sys()
    {
        static SysInfo s = Compute();
        return s;
    }

    std::string SysInfo::Label() const
    {
        std::string l = product;
        if (!displayVersion.empty()) l += " " + displayVersion;
        l += Fmt("  \xC2\xB7  %u.%u", build, ubr);
        return l;
    }
}
