#include "util.h"
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <aclapi.h>
#include <sddl.h>
#include <cstdarg>
#include <cstdio>
#include <ctime>

namespace xo
{
    std::wstring W(const std::string& s)
    {
        if (s.empty()) return {};
        int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
        std::wstring w((size_t)n, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
        return w;
    }

    std::string U(const std::wstring& w)
    {
        if (w.empty()) return {};
        int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
        std::string s((size_t)n, '\0');
        WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
        return s;
    }

    std::string Lower(std::string s)
    {
        for (char& c : s) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        return s;
    }

    std::string Trim(const std::string& s)
    {
        size_t a = s.find_first_not_of(" \t\r\n");
        if (a == std::string::npos) return {};
        size_t b = s.find_last_not_of(" \t\r\n");
        return s.substr(a, b - a + 1);
    }

    std::vector<std::string> Split(const std::string& s, char sep)
    {
        std::vector<std::string> out;
        size_t start = 0;
        for (;;)
        {
            size_t p = s.find(sep, start);
            out.push_back(s.substr(start, p == std::string::npos ? std::string::npos : p - start));
            if (p == std::string::npos) break;
            start = p + 1;
        }
        return out;
    }

    bool StartsWithI(const std::string& s, const std::string& prefix)
    {
        return s.size() >= prefix.size() && _strnicmp(s.c_str(), prefix.c_str(), prefix.size()) == 0;
    }

    std::string Fmt(const char* fmt, ...)
    {
        char buf[2048];
        va_list ap;
        va_start(ap, fmt);
        int n = vsnprintf(buf, sizeof(buf), fmt, ap);
        va_end(ap);
        if (n < (int)sizeof(buf)) return std::string(buf, n > 0 ? (size_t)n : 0);
        std::string big((size_t)n + 1, '\0');
        va_start(ap, fmt);
        vsnprintf(big.data(), big.size(), fmt, ap);
        va_end(ap);
        big.resize((size_t)n);
        return big;
    }

    // ------------------------------------------------------------------------------------------
    std::wstring ExePath()
    {
        wchar_t buf[MAX_PATH * 2];
        DWORD n = GetModuleFileNameW(nullptr, buf, (DWORD)std::size(buf));
        return std::wstring(buf, n);
    }

    std::wstring ExeDir()
    {
        std::wstring p = ExePath();
        size_t s = p.find_last_of(L"\\/");
        return s == std::wstring::npos ? L"." : p.substr(0, s);
    }

    static std::wstring KnownDir(REFKNOWNFOLDERID id, const wchar_t* fallbackEnv)
    {
        std::wstring dir;
        wchar_t* p = nullptr;
        if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p)) && p) { dir = p; CoTaskMemFree(p); }
        else
        {
            wchar_t buf[MAX_PATH];
            DWORD n = GetEnvironmentVariableW(fallbackEnv, buf, MAX_PATH);
            dir.assign(buf, n);
        }
        return dir;
    }

    bool EnsureDir(const std::wstring& dir)
    {
        if (dir.empty()) return false;
        int r = SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
        return r == ERROR_SUCCESS || r == ERROR_ALREADY_EXISTS || r == ERROR_FILE_EXISTS;
    }

    std::wstring ProgramDataDir()
    {
        std::wstring d = KnownDir(FOLDERID_ProgramData, L"ProgramData") + L"\\XO";
        EnsureDir(d);
        // %ProgramData% lets standard users create and modify files. XO's journal and backups there drive
        // elevated undo, so lock the folder: owner Administrators, full control for SYSTEM and Administrators,
        // read-only for everyone else, no inherited permissions. Done once per process, only when elevated.
        static bool locked = false;
        if (!locked && IsElevated())
        {
            locked = true;
            PSECURITY_DESCRIPTOR sd = nullptr;
            if (ConvertStringSecurityDescriptorToSecurityDescriptorW(L"O:BAD:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)(A;OICI;0x1200a9;;;BU)",
                                                                     SDDL_REVISION_1, &sd, nullptr))
            {
                BOOL present = FALSE, defaulted = FALSE;
                PACL dacl = nullptr;
                PSID owner = nullptr;
                GetSecurityDescriptorDacl(sd, &present, &dacl, &defaulted);
                GetSecurityDescriptorOwner(sd, &owner, &defaulted);
                SetNamedSecurityInfoW((LPWSTR)d.c_str(), SE_FILE_OBJECT,
                                      OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION,
                                      owner, nullptr, dacl, nullptr);
                LocalFree(sd);
            }
        }
        return d;
    }

    bool TrustedOwner(const std::wstring& path)
    {
        PSID owner = nullptr;
        PSECURITY_DESCRIPTOR sd = nullptr;
        if (GetNamedSecurityInfoW(path.c_str(), SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION, &owner, nullptr, nullptr, nullptr, &sd) != ERROR_SUCCESS)
            return false;
        const bool ok = owner && (IsWellKnownSid(owner, WinBuiltinAdministratorsSid) || IsWellKnownSid(owner, WinLocalSystemSid));
        LocalFree(sd);
        return ok;
    }

    std::wstring AppDataDir()
    {
        std::wstring d = KnownDir(FOLDERID_RoamingAppData, L"APPDATA") + L"\\XO";
        EnsureDir(d);
        return d;
    }

    bool FileExists(const std::wstring& path)
    {
        DWORD a = GetFileAttributesW(path.c_str());
        return a != INVALID_FILE_ATTRIBUTES;
    }

    bool ReadFileBytes(const std::wstring& path, std::vector<uint8_t>& out)
    {
        HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (f == INVALID_HANDLE_VALUE) return false;
        LARGE_INTEGER size{};
        bool ok = false;
        if (GetFileSizeEx(f, &size) && size.QuadPart >= 0 && size.QuadPart < 256ll * 1024 * 1024)
        {
            out.resize((size_t)size.QuadPart);
            DWORD got = 0;
            ok = out.empty() || (ReadFile(f, out.data(), (DWORD)out.size(), &got, nullptr) && got == out.size());
        }
        CloseHandle(f);
        return ok;
    }

    bool WriteFileBytes(const std::wstring& path, const void* data, size_t size)
    {
        HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE) return false;
        DWORD put = 0;
        bool ok = size == 0 || (WriteFile(f, data, (DWORD)size, &put, nullptr) && put == size);
        CloseHandle(f);
        return ok;
    }

    bool WriteFileText(const std::wstring& path, const std::string& utf8) { return WriteFileBytes(path, utf8.data(), utf8.size()); }

    std::string NowStamp()
    {
        SYSTEMTIME t; GetLocalTime(&t);
        return Fmt("%04d-%02d-%02d %02d:%02d:%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    }

    std::string NowFileStamp()
    {
        SYSTEMTIME t; GetLocalTime(&t);
        return Fmt("%04d%02d%02d-%02d%02d%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    }

    // ------------------------------------------------------------------------------------------
    std::wstring SystemExe(const wchar_t* name)
    {
        wchar_t dir[MAX_PATH];
        UINT n = GetSystemDirectoryW(dir, MAX_PATH);
        return std::wstring(dir, n) + L"\\" + name;
    }

    static std::string DecodeOutput(const std::string& raw)
    {
        // UTF-16LE (with or without BOM) is common for schtasks / some PowerShell paths.
        if (raw.size() >= 2 && (uint8_t)raw[0] == 0xFF && (uint8_t)raw[1] == 0xFE)
            return U(std::wstring((const wchar_t*)(raw.data() + 2), (raw.size() - 2) / 2));
        size_t zeros = 0;
        for (size_t i = 1; i < raw.size() && i < 64; i += 2) if (raw[i] == 0) zeros++;
        if (raw.size() >= 8 && zeros * 2 >= (raw.size() < 64 ? raw.size() : 64) / 2)
            return U(std::wstring((const wchar_t*)raw.data(), raw.size() / 2));
        // Valid UTF-8? keep it. Otherwise treat as OEM code page.
        if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, raw.data(), (int)raw.size(), nullptr, 0) > 0 || raw.empty())
            return raw;
        int n = MultiByteToWideChar(CP_OEMCP, 0, raw.data(), (int)raw.size(), nullptr, 0);
        std::wstring w((size_t)n, L'\0');
        MultiByteToWideChar(CP_OEMCP, 0, raw.data(), (int)raw.size(), w.data(), n);
        return U(w);
    }

    RunResult Run(const std::wstring& program, const std::wstring& args, uint32_t timeoutMs, const std::atomic<bool>* cancel)
    {
        RunResult r;
        SECURITY_ATTRIBUTES sa{ sizeof(sa), nullptr, TRUE };
        HANDLE rd = nullptr, wr = nullptr;
        if (!CreatePipe(&rd, &wr, &sa, 0)) return r;
        SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
        HANDLE nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);

        STARTUPINFOW si{ sizeof(si) };
        si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        si.hStdInput = nul; si.hStdOutput = wr; si.hStdError = wr;
        PROCESS_INFORMATION pi{};
        std::wstring cmdline = L"\"" + program + L"\"" + (args.empty() ? L"" : L" " + args);
        // A job object lets Cancel / timeout stop the whole process tree, not just the direct child.
        HANDLE job = CreateJobObjectW(nullptr, nullptr);
        if (job)
        {
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{};
            li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof(li));
        }
        BOOL ok = CreateProcessW(program.c_str(), cmdline.data(), nullptr, nullptr, TRUE,
                                 CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | CREATE_SUSPENDED, nullptr, nullptr, &si, &pi);
        if (ok)
        {
            if (job) AssignProcessToJobObject(job, pi.hProcess);
            ResumeThread(pi.hThread);
        }
        CloseHandle(wr);
        if (nul != INVALID_HANDLE_VALUE) CloseHandle(nul);
        if (!ok) { CloseHandle(rd); if (job) CloseHandle(job); return r; }
        r.started = true;

        std::string raw;
        const ULONGLONG t0 = GetTickCount64();
        char buf[4096];
        for (;;)
        {
            DWORD avail = 0;
            while (PeekNamedPipe(rd, nullptr, 0, nullptr, &avail, nullptr) && avail > 0)
            {
                DWORD got = 0;
                if (!ReadFile(rd, buf, avail < sizeof(buf) ? avail : (DWORD)sizeof(buf), &got, nullptr) || got == 0) break;
                raw.append(buf, got);
            }
            DWORD w = WaitForSingleObject(pi.hProcess, 30);
            if (w == WAIT_OBJECT_0) break;
            if (cancel && cancel->load()) { if (job) TerminateJobObject(job, 1); TerminateProcess(pi.hProcess, 1); r.cancelled = true; break; }
            if (timeoutMs && GetTickCount64() - t0 > timeoutMs) { if (job) TerminateJobObject(job, 1); TerminateProcess(pi.hProcess, 1); r.timedOut = true; break; }
        }
        // Final drain without blocking (a grandchild could still hold the write end open).
        DWORD avail = 0;
        while (PeekNamedPipe(rd, nullptr, 0, nullptr, &avail, nullptr) && avail > 0)
        {
            DWORD got = 0;
            if (!ReadFile(rd, buf, avail < sizeof(buf) ? avail : (DWORD)sizeof(buf), &got, nullptr) || got == 0) break;
            raw.append(buf, got);
        }
        DWORD code = 0xFFFFFFFF;
        GetExitCodeProcess(pi.hProcess, &code);
        r.exitCode = code;
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        CloseHandle(rd);
        if (job) CloseHandle(job);
        r.output = DecodeOutput(raw);
        return r;
    }

    RunResult RunPowerShell(const std::string& script, uint32_t timeoutMs, const std::atomic<bool>* cancel)
    {
        // -EncodedCommand avoids every quoting problem: base64 of the UTF-16LE script.
        std::wstring ws = W("$ProgressPreference='SilentlyContinue'; $ErrorActionPreference='Continue'; " + script);
        static const char* b64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        const uint8_t* p = (const uint8_t*)ws.data();
        const size_t n = ws.size() * 2;
        std::wstring enc;
        enc.reserve(n * 4 / 3 + 4);
        for (size_t i = 0; i < n; i += 3)
        {
            uint32_t v = (uint32_t)p[i] << 16 | (i + 1 < n ? (uint32_t)p[i + 1] << 8 : 0) | (i + 2 < n ? p[i + 2] : 0);
            enc += (wchar_t)b64[(v >> 18) & 63];
            enc += (wchar_t)b64[(v >> 12) & 63];
            enc += i + 1 < n ? (wchar_t)b64[(v >> 6) & 63] : L'=';
            enc += i + 2 < n ? (wchar_t)b64[v & 63] : L'=';
        }
        std::wstring ps = SystemExe(L"WindowsPowerShell\\v1.0\\powershell.exe");
        return Run(ps, L"-NoProfile -NonInteractive -ExecutionPolicy Bypass -EncodedCommand " + enc, timeoutMs, cancel);
    }

    // ------------------------------------------------------------------------------------------
    bool IsElevated()
    {
        HANDLE tok = nullptr;
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tok)) return false;
        TOKEN_ELEVATION e{};
        DWORD sz = 0;
        bool r = GetTokenInformation(tok, TokenElevation, &e, sizeof(e), &sz) && e.TokenIsElevated;
        CloseHandle(tok);
        return r;
    }

    bool RelaunchElevated(const std::wstring& extraArgs)
    {
        std::wstring exe = ExePath();
        SHELLEXECUTEINFOW sei{ sizeof(sei) };
        sei.fMask = SEE_MASK_NOASYNC;
        sei.lpVerb = L"runas";
        sei.lpFile = exe.c_str();
        sei.lpParameters = extraArgs.c_str();
        sei.nShow = SW_SHOWNORMAL;
        return ShellExecuteExW(&sei) != FALSE;
    }
}
