#include "engine.h"
#include "journal.h"
#include "sysinfo.h"
#include "util.h"

#include <windows.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <taskschd.h>
#include <wofapi.h>
#include <powrprof.h>
#include <srrestoreptapi.h>

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.Management.Deployment.h>

#include <algorithm>
#include <array>

namespace xo
{
    // ===========================================================================================
    // Registry primitives (sandbox-aware)
    // ===========================================================================================
    namespace
    {
        const char* HiveName(Hive h) { return h == Hive::HKLM ? "HKLM" : "HKCU"; }

        constexpr GUID kXoPerformance = { 0xb1dd26d3, 0x53de, 0x484e, { 0x94, 0x97, 0xa6, 0x5b, 0xd6, 0x6a, 0x1d, 0x15 } };
        constexpr GUID kWindowsPerformance = { 0x8c5e7fda, 0xe8bf, 0x4a96, { 0x9a, 0x85, 0xa6, 0xe2, 0x3a, 0x8c, 0x63, 0x5c } };
        constexpr wchar_t kPerformanceName[] = L"XO High Performance";
        constexpr char kSandboxPlan[] = "XO-SandboxPowerPlan";

        bool IsModernStandby()
        {
            SYSTEM_POWER_CAPABILITIES caps{};
            return GetPwrCapabilities(&caps) && caps.AoAc;
        }

        DWORD ReadPerformancePlan(bool& exists, bool& named)
        {
            wchar_t name[256]{};
            DWORD bytes = sizeof(name);
            const DWORD code = PowerReadFriendlyName(nullptr, &kXoPerformance, nullptr, nullptr,
                                                      reinterpret_cast<UCHAR*>(name), &bytes);
            exists = code == ERROR_SUCCESS || code == ERROR_MORE_DATA;
            named = code == ERROR_SUCCESS && std::wstring(name, wcsnlen(name, std::size(name))) == kPerformanceName;
            return exists || code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND ? ERROR_SUCCESS : code;
        }

        struct RegData
        {
            DWORD type = REG_NONE;
            std::vector<uint8_t> bytes;
        };

        enum class RegRead { Ok, NoKey, NoValue, Error };

        // Truncate on a UTF-8 character boundary (reports must stay valid UTF-8).
        std::string Clip(const std::string& s, size_t n)
        {
            if (s.size() <= n) return s;
            while (n > 0 && ((unsigned char)s[n] & 0xC0) == 0x80) n--;
            return s.substr(0, n) + "...";
        }

        std::string ErrText(DWORD code)
        {
            wchar_t* msg = nullptr;
            FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                           nullptr, code, MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US), (LPWSTR)&msg, 0, nullptr);
            std::string s = msg ? Trim(U(msg)) : std::string();
            if (msg) LocalFree(msg);
            return Fmt("error %lu%s%s", code, s.empty() ? "" : ": ", s.c_str());
        }

        std::string HrText(HRESULT hr)
        {
            if (HRESULT_FACILITY(hr) == FACILITY_WIN32) return ErrText(HRESULT_CODE(hr));
            return Fmt("HRESULT 0x%08lX", (unsigned long)hr);
        }

        std::vector<uint8_t> EncodeValue(const Action& a, DWORD& type)
        {
            std::vector<uint8_t> out;
            switch (a.type)
            {
            case RegType::Dword:
            {
                type = REG_DWORD;
                uint32_t v = (uint32_t)a.num;
                out.assign((const uint8_t*)&v, (const uint8_t*)&v + 4);
                break;
            }
            case RegType::Qword:
            {
                type = REG_QWORD;
                uint64_t v = a.num;
                out.assign((const uint8_t*)&v, (const uint8_t*)&v + 8);
                break;
            }
            case RegType::Sz:
            case RegType::ExpandSz:
            {
                type = a.type == RegType::Sz ? REG_SZ : REG_EXPAND_SZ;
                std::wstring w = W(a.str);
                out.assign((const uint8_t*)w.c_str(), (const uint8_t*)(w.c_str() + w.size() + 1));
                break;
            }
            case RegType::Binary:
            {
                type = REG_BINARY;
                auto hv = [](char c) -> int { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
                for (size_t i = 0; i + 1 < a.str.size(); )
                {
                    const int h1 = hv(a.str[i]), h2 = hv(a.str[i + 1]);
                    if (h1 < 0) { i++; continue; }      // skip separators such as spaces or commas
                    if (h2 < 0) break;
                    out.push_back((uint8_t)(h1 << 4 | h2));
                    i += 2;
                }
                break;
            }
            case RegType::MultiSz:
            {
                type = REG_MULTI_SZ;
                std::wstring w;
                if (!a.str.empty())
                    for (const std::string& part : Split(a.str, '\n')) { w += W(part); w.push_back(L'\0'); }
                w.push_back(L'\0');
                out.assign((const uint8_t*)w.data(), (const uint8_t*)(w.data() + w.size()));
                break;
            }
            }
            return out;
        }

        std::wstring WStrFromReg(const std::vector<uint8_t>& b)
        {
            std::wstring w((const wchar_t*)b.data(), b.size() / sizeof(wchar_t));
            while (!w.empty() && w.back() == L'\0') w.pop_back();
            return w;
        }

        std::string ValueToText(const RegData& d)
        {
            switch (d.type)
            {
            case REG_DWORD: return d.bytes.size() >= 4 ? std::to_string(*(const uint32_t*)d.bytes.data()) : "?";
            case REG_QWORD: return d.bytes.size() >= 8 ? std::to_string(*(const uint64_t*)d.bytes.data()) : "?";
            case REG_SZ:
            case REG_EXPAND_SZ: return "\"" + U(WStrFromReg(d.bytes)) + "\"";
            case REG_MULTI_SZ:
            {
                std::wstring w = WStrFromReg(d.bytes);
                std::string s;
                size_t start = 0;
                while (start < w.size())
                {
                    size_t z = w.find(L'\0', start);
                    if (z == std::wstring::npos) z = w.size();
                    if (!s.empty()) s += ", ";
                    s += U(w.substr(start, z - start));
                    start = z + 1;
                }
                return "[" + s + "]";
            }
            case REG_BINARY:
            {
                std::string h;
                static const char* hx = "0123456789abcdef";
                for (size_t i = 0; i < d.bytes.size() && i < 16; i++) { h += hx[d.bytes[i] >> 4]; h += hx[d.bytes[i] & 15]; }
                return "hex:" + h + (d.bytes.size() > 16 ? "..." : "");
            }
            default: return Fmt("(%zu bytes, type %lu)", d.bytes.size(), d.type);
            }
        }

        bool ValueMatches(const Action& a, const RegData& d)
        {
            DWORD wantType = 0;
            std::vector<uint8_t> want = EncodeValue(a, wantType);
            switch (a.type)
            {
            case RegType::Dword:
                return d.type == REG_DWORD && d.bytes.size() >= 4 && *(const uint32_t*)d.bytes.data() == (uint32_t)a.num;
            case RegType::Qword:
                return d.type == REG_QWORD && d.bytes.size() >= 8 && *(const uint64_t*)d.bytes.data() == a.num;
            case RegType::Sz:
            case RegType::ExpandSz:
                return (d.type == REG_SZ || d.type == REG_EXPAND_SZ) && _wcsicmp(WStrFromReg(d.bytes).c_str(), W(a.str).c_str()) == 0;
            case RegType::Binary:
            {
                if (d.type != REG_BINARY) return false;
                if (d.bytes == want) return true;
                // Zero bytes after the first 4 mean "don't care" (StartupApproved: 4-byte state + timestamp that
                // Task Manager fills in). Compare the 4-byte head only in that case.
                bool zeroTail = want.size() > 4;
                for (size_t i = 4; i < want.size() && zeroTail; i++) zeroTail = want[i] == 0;
                return zeroTail && d.bytes.size() == want.size() && std::equal(want.begin(), want.begin() + 4, d.bytes.begin());
            }
            case RegType::MultiSz:
            {
                if (d.type != REG_MULTI_SZ) return false;
                std::wstring got = WStrFromReg(d.bytes), exp = WStrFromReg(want);
                return got == exp;
            }
            }
            return false;
        }
    }

    struct Engine::Impl
    {
        Engine* e = nullptr;
        ITaskService* ts = nullptr;
        bool tsTried = false;
        bool blockedByOS = false;        // set by the last Svc/Task change that Windows itself refused

        // Windows Defender Tamper Protection: on by default on recent builds, it refuses changes to
        // the Defender services (and some keys) even for administrators. Best-effort read.
        bool TamperProtectionOn()
        {
            RegData d;
            if (Read(Hive::HKLM, "SOFTWARE\\Microsoft\\Windows Defender\\Features", "TamperProtection", d) == RegRead::Ok
                && d.type == REG_DWORD && d.bytes.size() >= 4)
                return (*(const uint32_t*)d.bytes.data()) != 0;
            return false;
        }

        HKEY Root(Hive h) const { return e->opt_.sandbox ? HKEY_CURRENT_USER : (h == Hive::HKLM ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER); }
        std::wstring Path(Hive h, const std::string& key) const
        {
            if (!e->opt_.sandbox) return W(key);
            return e->opt_.sandboxKey + (h == Hive::HKLM ? L"\\HKLM\\" : L"\\HKCU\\") + W(key);
        }

        RegRead Read(Hive h, const std::string& key, const std::string& name, RegData& out)
        {
            HKEY k = nullptr;
            LONG r = RegOpenKeyExW(Root(h), Path(h, key).c_str(), 0, KEY_QUERY_VALUE | KEY_WOW64_64KEY, &k);
            if (r == ERROR_FILE_NOT_FOUND || r == ERROR_PATH_NOT_FOUND) return RegRead::NoKey;
            if (r != ERROR_SUCCESS) return RegRead::Error;
            std::wstring wn = W(name);
            DWORD type = 0, size = 0;
            r = RegQueryValueExW(k, wn.c_str(), nullptr, &type, nullptr, &size);
            if (r == ERROR_FILE_NOT_FOUND) { RegCloseKey(k); return RegRead::NoValue; }
            if (r != ERROR_SUCCESS && r != ERROR_MORE_DATA) { RegCloseKey(k); return RegRead::Error; }
            out.type = type;
            out.bytes.resize(size);
            r = RegQueryValueExW(k, wn.c_str(), nullptr, &type, out.bytes.empty() ? nullptr : out.bytes.data(), &size);
            RegCloseKey(k);
            if (r != ERROR_SUCCESS) return RegRead::Error;
            out.bytes.resize(size);
            return RegRead::Ok;
        }

        // 1 = exists, 0 = absent, -1 = cannot tell (access denied or other error)
        int KeyState(Hive h, const std::string& key)
        {
            HKEY k = nullptr;
            LONG r = RegOpenKeyExW(Root(h), Path(h, key).c_str(), 0, KEY_QUERY_VALUE | KEY_WOW64_64KEY, &k);
            if (r == ERROR_SUCCESS) { RegCloseKey(k); return 1; }
            if (r == ERROR_FILE_NOT_FOUND || r == ERROR_PATH_NOT_FOUND) return 0;
            return -1;
        }
        bool KeyExists(Hive h, const std::string& key) { return KeyState(h, key) == 1; }

        // Deepest ancestor path (including key itself) that does not exist yet, or "" if key exists.
        std::string FirstMissing(Hive h, const std::string& key)
        {
            if (KeyExists(h, key)) return {};
            std::string cur = key;
            for (;;)
            {
                size_t p = cur.find_last_of('\\');
                if (p == std::string::npos) return cur;
                std::string parent = cur.substr(0, p);
                if (KeyExists(h, parent)) return cur;
                cur = parent;
            }
        }

        bool Write(Hive h, const std::string& key, const std::string& name, DWORD type, const std::vector<uint8_t>& data, std::string& err)
        {
            HKEY k = nullptr;
            LONG r = RegCreateKeyExW(Root(h), Path(h, key).c_str(), 0, nullptr, 0, KEY_SET_VALUE | KEY_QUERY_VALUE | KEY_WOW64_64KEY, nullptr, &k, nullptr);
            if (r != ERROR_SUCCESS) { err = Fmt("open %s\\%s: %s", HiveName(h), key.c_str(), ErrText(r).c_str()); return false; }
            r = RegSetValueExW(k, W(name).c_str(), 0, type, data.empty() ? nullptr : data.data(), (DWORD)data.size());
            RegCloseKey(k);
            if (r != ERROR_SUCCESS) { err = Fmt("set %s\\%s\\%s: %s", HiveName(h), key.c_str(), name.c_str(), ErrText(r).c_str()); return false; }
            return true;
        }

        bool DeleteValue(Hive h, const std::string& key, const std::string& name, std::string& err)
        {
            HKEY k = nullptr;
            LONG r = RegOpenKeyExW(Root(h), Path(h, key).c_str(), 0, KEY_SET_VALUE | KEY_WOW64_64KEY, &k);
            if (r == ERROR_FILE_NOT_FOUND || r == ERROR_PATH_NOT_FOUND) return true;
            if (r != ERROR_SUCCESS) { err = Fmt("open %s\\%s: %s", HiveName(h), key.c_str(), ErrText(r).c_str()); return false; }
            r = RegDeleteValueW(k, W(name).c_str());
            RegCloseKey(k);
            if (r == ERROR_SUCCESS || r == ERROR_FILE_NOT_FOUND) return true;
            err = Fmt("delete %s\\%s\\%s: %s", HiveName(h), key.c_str(), name.c_str(), ErrText(r).c_str());
            return false;
        }

        bool DeleteTree(Hive h, const std::string& key, std::string& err)
        {
            std::wstring path = Path(h, key);
            size_t p = path.find_last_of(L'\\');
            if (p == std::wstring::npos) { err = "refusing to delete a root key"; return false; }
            HKEY parent = nullptr;
            LONG r = RegOpenKeyExW(Root(h), path.substr(0, p).c_str(), 0, KEY_ALL_ACCESS | KEY_WOW64_64KEY, &parent);
            if (r == ERROR_FILE_NOT_FOUND || r == ERROR_PATH_NOT_FOUND) return true;
            if (r != ERROR_SUCCESS) { err = Fmt("open parent of %s\\%s: %s", HiveName(h), key.c_str(), ErrText(r).c_str()); return false; }
            r = RegDeleteTreeW(parent, path.substr(p + 1).c_str());
            if (r == ERROR_SUCCESS) r = RegDeleteKeyExW(parent, path.substr(p + 1).c_str(), KEY_WOW64_64KEY, 0);
            RegCloseKey(parent);
            if (r == ERROR_SUCCESS || r == ERROR_FILE_NOT_FOUND) return true;
            err = Fmt("delete key %s\\%s: %s", HiveName(h), key.c_str(), ErrText(r).c_str());
            return false;
        }

        bool IsEmptyKey(Hive h, const std::string& key)
        {
            HKEY k = nullptr;
            if (RegOpenKeyExW(Root(h), Path(h, key).c_str(), 0, KEY_QUERY_VALUE | KEY_WOW64_64KEY, &k) != ERROR_SUCCESS) return false;
            DWORD subkeys = 0, values = 0;
            LONG r = RegQueryInfoKeyW(k, nullptr, nullptr, nullptr, &subkeys, nullptr, nullptr, &values, nullptr, nullptr, nullptr, nullptr);
            RegCloseKey(k);
            return r == ERROR_SUCCESS && subkeys == 0 && values == 0;
        }

        // Record every value of a key tree (for undoing RegDelKey).
        void DumpTree(Hive h, const std::string& key, Journal* j)
        {
            HKEY k = nullptr;
            if (RegOpenKeyExW(Root(h), Path(h, key).c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &k) != ERROR_SUCCESS) return;
            j->RegKey(h, key);
            for (DWORD i = 0;; i++)
            {
                wchar_t name[16384]; DWORD nlen = 16384, type = 0, size = 0;
                LONG r = RegEnumValueW(k, i, name, &nlen, nullptr, &type, nullptr, &size);
                if (r != ERROR_SUCCESS) break;
                std::vector<uint8_t> data(size);
                nlen = 16384;
                if (RegEnumValueW(k, i, name, &nlen, nullptr, &type, data.empty() ? nullptr : data.data(), &size) == ERROR_SUCCESS)
                {
                    data.resize(size);
                    j->RegValue(h, key, U(std::wstring(name, nlen)), type, data);
                }
            }
            for (DWORD i = 0;; i++)
            {
                wchar_t name[256]; DWORD nlen = 256;
                if (RegEnumKeyExW(k, i, name, &nlen, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
                DumpTree(h, key + "\\" + U(std::wstring(name, nlen)), j);
            }
            RegCloseKey(k);
        }

        // ---- services ---------------------------------------------------------------------
        std::string SvcKey(const std::string& name) const { return "SYSTEM\\CurrentControlSet\\Services\\" + name; }

        // Start type from the registry (works unelevated). false = service absent.
        bool SvcStart(const std::string& name, uint32_t& start, bool& readable)
        {
            readable = true;
            RegData d;
            RegRead r = Read(Hive::HKLM, SvcKey(name), "Start", d);
            if (r == RegRead::NoKey || r == RegRead::NoValue) return false;
            if (r != RegRead::Ok || d.type != REG_DWORD || d.bytes.size() < 4) { readable = false; return false; }
            start = *(const uint32_t*)d.bytes.data();
            return true;
        }

        SC_HANDLE OpenServiceHandle(const std::string& name, DWORD access, DWORD& error)
        {
            SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
            if (!scm) { error = GetLastError(); return nullptr; }
            SC_HANDLE service = OpenServiceW(scm, W(name).c_str(), access);
            if (!service) error = GetLastError();
            CloseServiceHandle(scm);
            return service;
        }

        bool SvcRunning(const std::string& name)
        {
            if (e->opt_.sandbox) return false;
            DWORD error = 0;
            SC_HANDLE service = OpenServiceHandle(name, SERVICE_QUERY_STATUS, error);
            if (!service) return false;
            SERVICE_STATUS status{};
            const bool running = QueryServiceStatus(service, &status) && status.dwCurrentState == SERVICE_RUNNING;
            CloseServiceHandle(service);
            return running;
        }

        bool StartStoppedService(const std::string& name, std::string& err)
        {
            if (e->opt_.sandbox) return true;
            DWORD error = 0;
            SC_HANDLE service = OpenServiceHandle(name, SERVICE_START, error);
            if (service)
            {
                if (!StartServiceW(service, 0, nullptr)) error = GetLastError();
                CloseServiceHandle(service);
            }
            if (!error || error == ERROR_SERVICE_ALREADY_RUNNING) return true;
            err = "restart service " + name + ": " + ErrText(error);
            return false;
        }

        bool SvcSet(const std::string& name, uint32_t start, bool stopNow, std::string& err, const LogFn& log)
        {
            if (e->opt_.sandbox)
            {
                DWORD t = REG_DWORD;
                Action a; a.type = RegType::Dword; a.num = start;
                return Write(Hive::HKLM, SvcKey(name), "Start", REG_DWORD, EncodeValue(a, t), err);
            }
            bool ok = false;
            DWORD lastErr = 0;
            SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
            if (scm)
            {
                SC_HANDLE s = OpenServiceW(scm, W(name).c_str(), SERVICE_CHANGE_CONFIG | SERVICE_STOP | SERVICE_QUERY_STATUS);
                if (s)
                {
                    if (ChangeServiceConfigW(s, SERVICE_NO_CHANGE, start, SERVICE_NO_CHANGE, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr))
                        ok = true;
                    else
                    {
                        lastErr = GetLastError();
                        err = "change config: " + ErrText(lastErr);
                    }
                    if (ok && stopNow && (start == START_DISABLED || start == START_MANUAL))
                    {
                        SERVICE_STATUS st{};
                        if (ControlService(s, SERVICE_CONTROL_STOP, &st))
                        {
                            for (int i = 0; i < 30 && st.dwCurrentState != SERVICE_STOPPED; i++)
                            {
                                Sleep(100);
                                if (!QueryServiceStatus(s, &st)) break;
                            }
                        }
                        else
                        {
                            DWORD ec = GetLastError();
                            if (ec != ERROR_SERVICE_NOT_ACTIVE && log) log("    (" + name + " keeps running until restart: " + ErrText(ec) + ")");
                        }
                    }
                    CloseServiceHandle(s);
                }
                else { lastErr = GetLastError(); err = "open service: " + ErrText(lastErr); }
                CloseServiceHandle(scm);
            }
            else { lastErr = GetLastError(); err = "open service manager: " + ErrText(lastErr); }

            if (!ok && lastErr == ERROR_ACCESS_DENIED)
            {
                // Protected / per-user template services: the SCM refuses, the registry value may still be writable.
                std::string err2;
                DWORD t = REG_DWORD;
                Action a; a.type = RegType::Dword; a.num = start;
                if (Write(Hive::HKLM, SvcKey(name), "Start", REG_DWORD, EncodeValue(a, t), err2))
                {
                    if (log) log("    (" + name + ": set through the registry; takes effect after restart)");
                    err.clear();
                    ok = true;
                }
                else
                {
                    // Both paths refused: Windows is protecting this service (Tamper Protection for the
                    // Defender services, or a protected-process service). The user can't change it from here.
                    blockedByOS = true;
                    err = TamperProtectionOn()
                        ? "blocked by Tamper Protection. Turn it off in Windows Security "
                          "(Virus & threat protection \xE2\x80\xBA Manage settings \xE2\x80\xBA Tamper Protection), then apply again."
                        : "blocked by Windows: this is a protected system service and can't be changed from here.";
                }
            }
            return ok;
        }

        bool SvcDelete(const std::string& name, std::string& err)
        {
            if (e->opt_.sandbox) return DeleteTree(Hive::HKLM, SvcKey(name), err);
            SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
            if (!scm) { err = "open service manager: " + ErrText(GetLastError()); return false; }
            bool ok = false;
            SC_HANDLE s = OpenServiceW(scm, W(name).c_str(), DELETE | SERVICE_STOP | SERVICE_QUERY_STATUS);
            if (s)
            {
                SERVICE_STATUS st{};
                ControlService(s, SERVICE_CONTROL_STOP, &st);
                if (DeleteService(s) || GetLastError() == ERROR_SERVICE_MARKED_FOR_DELETE) ok = true;
                else err = "delete service: " + ErrText(GetLastError());
                CloseServiceHandle(s);
            }
            else
            {
                DWORD ec = GetLastError();
                if (ec == ERROR_SERVICE_DOES_NOT_EXIST) ok = true;
                else err = "open service: " + ErrText(ec);
            }
            CloseServiceHandle(scm);
            return ok;
        }

        // ---- scheduled tasks ---------------------------------------------------------------
        std::string TaskKey(const std::string& path) const { return "XO-SandboxTasks\\" + path; }

        bool Tasks()
        {
            if (ts) return true;
            if (tsTried) return false;
            tsTried = true;
            if (FAILED(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_ITaskService, (void**)&ts))) { ts = nullptr; return false; }
            VARIANT empty; VariantInit(&empty);
            if (FAILED(ts->Connect(empty, empty, empty, empty))) { ts->Release(); ts = nullptr; return false; }
            return true;
        }

        static void SplitTask(const std::string& path, std::wstring& folder, std::wstring& name)
        {
            size_t p = path.find_last_of('\\');
            folder = L"\\" + (p == std::string::npos ? std::wstring() : W(path.substr(0, p)));
            name = W(p == std::string::npos ? path : path.substr(p + 1));
        }

        // S_OK + task, or an HRESULT (absent = HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND / PATH_NOT_FOUND))
        HRESULT GetTask(const std::string& path, IRegisteredTask** out, ITaskFolder** folderOut = nullptr)
        {
            *out = nullptr;
            if (!Tasks()) return E_FAIL;
            std::wstring folder, name;
            SplitTask(path, folder, name);
            ITaskFolder* f = nullptr;
            BSTR bf = SysAllocString(folder.c_str());
            HRESULT hr = ts->GetFolder(bf, &f);
            SysFreeString(bf);
            if (FAILED(hr)) return hr;
            BSTR bn = SysAllocString(name.c_str());
            hr = f->GetTask(bn, out);
            SysFreeString(bn);
            if (folderOut && SUCCEEDED(hr)) *folderOut = f;
            else f->Release();
            return hr;
        }

        static bool IsAbsent(HRESULT hr)
        {
            return hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) || hr == HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND);
        }

        // 1 = enabled, 0 = disabled, -1 = absent, -2 = unreadable
        int TaskState(const std::string& path)
        {
            if (e->opt_.sandbox)
            {
                RegData d;
                RegRead r = Read(Hive::HKLM, TaskKey(path), "Enabled", d);
                if (r != RegRead::Ok) return -1;
                return (d.bytes.size() >= 4 && *(const uint32_t*)d.bytes.data()) ? 1 : 0;
            }
            IRegisteredTask* t = nullptr;
            HRESULT hr = GetTask(path, &t);
            if (IsAbsent(hr)) return -1;
            if (FAILED(hr) || !t) return -2;
            VARIANT_BOOL en = VARIANT_FALSE;
            hr = t->get_Enabled(&en);
            t->Release();
            if (FAILED(hr)) return -2;
            return en ? 1 : 0;
        }

        bool TaskSetEnabled(const std::string& path, bool on, std::string& err)
        {
            if (e->opt_.sandbox)
            {
                DWORD t = REG_DWORD;
                Action a; a.type = RegType::Dword; a.num = on ? 1 : 0;
                return Write(Hive::HKLM, TaskKey(path), "Enabled", REG_DWORD, EncodeValue(a, t), err);
            }
            IRegisteredTask* t = nullptr;
            HRESULT hr = GetTask(path, &t);
            if (IsAbsent(hr)) return true;
            if (FAILED(hr) || !t) { err = "open task: " + HrText(hr); return false; }
            hr = t->put_Enabled(on ? VARIANT_TRUE : VARIANT_FALSE);
            t->Release();
            if (FAILED(hr))
            {
                if (hr == HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED))
                {
                    blockedByOS = true;
                    err = "blocked by Windows: this scheduled task is protected and can't be changed from here.";
                }
                else err = Fmt("%s task: ", on ? "enable" : "disable") + HrText(hr);
                return false;
            }
            return true;
        }

        bool TaskXml(const std::string& path, std::wstring& xml)
        {
            IRegisteredTask* t = nullptr;
            if (FAILED(GetTask(path, &t)) || !t) return false;
            BSTR b = nullptr;
            HRESULT hr = t->get_Xml(&b);
            t->Release();
            if (FAILED(hr) || !b) return false;
            xml.assign(b, SysStringLen(b));
            SysFreeString(b);
            return true;
        }

        bool TaskDelete(const std::string& path, std::string& err)
        {
            if (e->opt_.sandbox) return DeleteTree(Hive::HKLM, TaskKey(path), err);
            IRegisteredTask* t = nullptr;
            ITaskFolder* f = nullptr;
            HRESULT hr = GetTask(path, &t, &f);
            if (IsAbsent(hr)) return true;
            if (FAILED(hr) || !t) { err = "open task: " + HrText(hr); return false; }
            t->Release();
            std::wstring folder, name;
            SplitTask(path, folder, name);
            BSTR bn = SysAllocString(name.c_str());
            hr = f->DeleteTask(bn, 0);
            SysFreeString(bn);
            f->Release();
            if (FAILED(hr) && !IsAbsent(hr)) { err = "delete task: " + HrText(hr); return false; }
            return true;
        }

        ~Impl() { if (ts) ts->Release(); }
    };

    // ===========================================================================================
    Engine::Engine(EngineOptions opt) : opt_(std::move(opt)), impl_(std::make_unique<Impl>())
    {
        impl_->e = this;
        if (!opt_.build) opt_.build = Sys().build;
    }

    Engine::~Engine()
    {
        impl_.reset();
        if (comInit_) CoUninitialize();
    }

    bool Engine::Init()
    {
        HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        comInit_ = SUCCEEDED(hr);
        return comInit_ || hr == RPC_E_CHANGED_MODE;
    }

    std::wstring Engine::BackupDir() const
    {
        std::wstring d = opt_.backupDir.empty() ? ProgramDataDir() + L"\\Backups" : opt_.backupDir;
        EnsureDir(d);
        return d;
    }

    // ---- packages -----------------------------------------------------------------------------
    void Engine::RefreshPackages()
    {
        pkgInstalled_.clear();
        pkgProvisioned_.clear();
        pkgOk_ = false;
        pkgProvisionedOk_ = false;
        if (opt_.sandbox)
        {
            HKEY k = nullptr;
            std::wstring path = opt_.sandboxKey + L"\\Packages";
            if (RegOpenKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, KEY_READ, &k) == ERROR_SUCCESS)
            {
                for (DWORD i = 0;; i++)
                {
                    wchar_t name[256]; DWORD n = 256;
                    if (RegEnumKeyExW(k, i, name, &n, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
                    pkgInstalled_.insert(Lower(U(std::wstring(name, n))));
                }
                RegCloseKey(k);
            }
            pkgOk_ = true;
            return;
        }
        try
        {
            using namespace winrt::Windows::Management::Deployment;
            PackageManager pm;
            const bool all = Sys().elevated;
            auto add = [&](auto const& pkgs, std::unordered_set<std::string>& set) {
                for (auto const& p : pkgs) set.insert(Lower(winrt::to_string(p.Id().Name())));
            };
            if (all) add(pm.FindPackages(), pkgInstalled_);
            else add(pm.FindPackagesForUser(L""), pkgInstalled_);
            pkgOk_ = true;
            if (all)
            {
                try
                {
                    add(pm.FindProvisionedPackages(), pkgProvisioned_);
                    pkgProvisionedOk_ = true;
                }
                catch (...) {}
            }
        }
        catch (...) { pkgOk_ = false; }
    }

    static bool PkgMatch(const std::unordered_set<std::string>& set, const std::string& wanted)
    {
        std::string w = Lower(wanted);
        if (!w.empty() && w.back() == '*')
        {
            w.pop_back();
            for (const std::string& n : set) if (n.compare(0, w.size(), w) == 0) return true;
            return false;
        }
        return set.count(w) != 0;
    }

    // ---- probing ------------------------------------------------------------------------------
    Probe Engine::ProbeAction(const Action& a)
    {
        Probe p;
        auto& I = *impl_;
        switch (a.op)
        {
        case Op::RegSet:
        {
            RegData d;
            RegRead r = I.Read(a.hive, a.key, a.name, d);
            if (r == RegRead::Error) { p.current = "unreadable"; p.error = true; return p; }
            if (r != RegRead::Ok) { p.r = ProbeResult::Differs; p.current = "not set"; return p; }
            p.current = ValueToText(d);
            p.r = ValueMatches(a, d) ? ProbeResult::Match : ProbeResult::Differs;
            return p;
        }
        case Op::RegDel:
        {
            RegData d;
            RegRead r = I.Read(a.hive, a.key, a.name, d);
            if (r == RegRead::Error) { p.current = "unreadable"; p.error = true; return p; }
            if (r != RegRead::Ok) { p.r = ProbeResult::Match; p.current = "not set"; return p; }
            p.r = ProbeResult::Differs; p.current = ValueToText(d);
            return p;
        }
        case Op::RegDelKey:
        {
            const int ks = I.KeyState(a.hive, a.key);
            if (ks < 0) { p.current = "unreadable"; p.error = true; return p; }
            if (ks) { p.r = ProbeResult::Differs; p.current = "present"; }
            else { p.r = ProbeResult::Match; p.current = "absent"; }
            return p;
        }
        case Op::SvcStart:
        {
            uint32_t start = 0; bool readable = true;
            if (!I.SvcStart(a.key, start, readable))
            {
                if (!readable) { p.current = "unreadable"; p.error = true; return p; }
                p.r = ProbeResult::Absent; p.current = "not installed"; return p;
            }
            static const char* names[] = { "boot", "system", "automatic", "manual", "disabled" };
            p.current = start <= 4 ? names[start] : std::to_string(start);
            p.r = start == (uint32_t)a.num ? ProbeResult::Match : ProbeResult::Differs;
            return p;
        }
        case Op::SvcDelete:
        {
            uint32_t start = 0; bool readable = true;
            if (I.SvcStart(a.key, start, readable)) { p.r = ProbeResult::Differs; p.current = "installed"; }
            else if (readable) { p.r = ProbeResult::Absent; p.current = "not installed"; }
            else { p.current = "unreadable"; p.error = true; }
            return p;
        }
        case Op::TaskEnable:
        case Op::TaskDisable:
        case Op::TaskDelete:
        {
            int s = I.TaskState(a.key);
            if (s == -2) { p.current = "unreadable"; p.error = true; return p; }
            if (s == -1) { p.r = ProbeResult::Absent; p.current = "not present"; return p; }
            p.current = s ? "enabled" : "disabled";
            if (a.op == Op::TaskDelete) p.r = ProbeResult::Differs;
            else p.r = (s == 1) == (a.op == Op::TaskEnable) ? ProbeResult::Match : ProbeResult::Differs;
            return p;
        }
        case Op::AppxRemove:
            if (!pkgOk_) { p.current = "unknown"; p.error = true; return p; }
            if (PkgMatch(pkgInstalled_, a.key)) { p.r = ProbeResult::Differs; p.current = "installed"; }
            else if (PkgMatch(pkgProvisioned_, a.key)) { p.r = ProbeResult::Differs; p.current = "provisioned"; }
            else if (!opt_.sandbox && !Sys().elevated) p.current = "not installed for you (other users need administrator to check)";
            else if (!opt_.sandbox && !pkgProvisionedOk_) { p.current = "could not check provisioned apps"; p.error = true; }
            else { p.r = ProbeResult::Absent; p.current = "not installed"; }
            return p;
        case Op::Cmd:
        case Op::PowerShell:
            p.current = "not observable";
            return p;
        case Op::CreatePerformancePlan:
        {
            bool exists = false, named = false;
            if (opt_.sandbox)
            {
                named = exists = I.KeyState(Hive::HKLM, kSandboxPlan) == 1;
            }
            else
            {
                if (ReadPerformancePlan(exists, named) != ERROR_SUCCESS)
                {
                    p.current = "could not read power plans";
                    p.error = true;
                    return p;
                }
                if (!exists && IsModernStandby())
                {
                    p.current = "unavailable on Modern Standby";
                    p.r = ProbeResult::Absent;
                    return p;
                }
            }
            p.current = named ? "XO High Performance is available" : exists ? "plan ID is already in use" : "XO plan is absent";
            p.r = named ? ProbeResult::Match : ProbeResult::Differs;
            return p;
        }
        case Op::ProbeWof:
        {
            if (opt_.sandbox) { p.current = "n/a in sandbox"; return p; }
            wchar_t path[MAX_PATH * 2];
            ExpandEnvironmentStringsW(W(a.key).c_str(), path, (DWORD)std::size(path));
            if (!FileExists(path)) { p.current = "file missing"; return p; }
            BOOL ext = FALSE; ULONG provider = 0;
            WOF_FILE_COMPRESSION_INFO_V1 info{};
            ULONG len = sizeof(info);
            HRESULT hr = WofIsExternalFile(path, &ext, &provider, &info, &len);
            if (FAILED(hr)) { p.current = "unreadable"; p.error = true; return p; }
            const bool compressed = ext && provider == WOF_PROVIDER_FILE;
            p.current = compressed ? "compressed" : "not compressed";
            p.r = compressed ? ProbeResult::Match : ProbeResult::Differs;
            return p;
        }
        case Op::ProbeFileAbsent:
        {
            if (opt_.sandbox) { p.current = "n/a in sandbox"; return p; }
            wchar_t path[MAX_PATH * 2];
            ExpandEnvironmentStringsW(W(a.key).c_str(), path, (DWORD)std::size(path));
            const bool exists = FileExists(path);
            p.current = exists ? "present" : "absent";
            p.r = exists ? ProbeResult::Differs : ProbeResult::Match;
            return p;
        }
        case Op::ProbeHibernate:
        {
            if (opt_.sandbox) { p.current = "n/a in sandbox"; return p; }
            SYSTEM_POWER_CAPABILITIES caps{};
            if (!GetPwrCapabilities(&caps)) { p.current = "unreadable"; p.error = true; return p; }
            const bool on = caps.HiberFilePresent != 0;
            p.current = on ? "on" : "off";
            p.r = (on ? 1u : 0u) == (uint32_t)a.num ? ProbeResult::Match : ProbeResult::Differs;
            return p;
        }
        }
        return p;
    }

    State Engine::Detect(const Tweak& t, std::vector<Probe>* perAction)
    {
        if (perAction) perAction->clear();
        if (!opt_.sandbox && !SupportsBuild(t, opt_.build)) return State::NotApplicable;
        const std::vector<Action>& list = t.detect.empty() ? t.apply : t.detect;
        int match = 0, differs = 0, absent = 0, errors = 0;
        for (const Action& a : list)
        {
            Probe p = ProbeAction(a);
            if (perAction) perAction->push_back(p);
            switch (p.r)
            {
            case ProbeResult::Match: match++; break;
            case ProbeResult::Differs: differs++; break;
            case ProbeResult::Absent: absent++; break;
            default: errors += p.error ? 1 : 0; break;
            }
        }
        // Something exists but could not be read: never claim the tweak is fully applied.
        if (errors && differs == 0) return (match + absent) ? State::Partial : State::Unknown;
        if (match + differs + absent == 0) return State::Unknown;
        if (differs == 0) return match == 0 ? State::NotPresent : State::Applied;
        if (match == 0) return State::NotApplied;
        return State::Partial;
    }

    // ---- execution ----------------------------------------------------------------------------
    static std::wstring ResolveProgram(const std::string& program)
    {
        std::wstring p = W(program);
        if (p.find_first_of(L"\\/") != std::wstring::npos) return p;
        std::wstring sys = SystemExe(p.c_str());
        if (FileExists(sys)) return sys;
        if (p.find(L'.') == std::wstring::npos && FileExists(sys + L".exe")) return sys + L".exe";
        return p;
    }

    bool Engine::Run(const Action& a, Journal* j, std::string& err, const LogFn& log)
    {
        auto& I = *impl_;
        err.clear();
        I.blockedByOS = false;
        switch (a.op)
        {
        case Op::RegSet:
        {
            RegData prior;
            RegRead r = I.Read(a.hive, a.key, a.name, prior);
            if (r == RegRead::Error) { err = Fmt("cannot read %s\\%s\\%s before changing it", HiveName(a.hive), a.key.c_str(), a.name.c_str()); return false; }
            if (j)
            {
                if (r == RegRead::Ok) j->RegValue(a.hive, a.key, a.name, prior.type, prior.bytes);
                else j->RegAbsent(a.hive, a.key, a.name, I.FirstMissing(a.hive, a.key));
            }
            DWORD type = 0;
            std::vector<uint8_t> data = EncodeValue(a, type);
            return I.Write(a.hive, a.key, a.name, type, data, err);
        }
        case Op::RegDel:
        {
            RegData prior;
            const RegRead r = I.Read(a.hive, a.key, a.name, prior);
            if (r == RegRead::Error) { err = Fmt("cannot read %s\\%s\\%s before deleting it", HiveName(a.hive), a.key.c_str(), a.name.c_str()); return false; }
            if (r == RegRead::Ok && j) j->RegValue(a.hive, a.key, a.name, prior.type, prior.bytes);
            return I.DeleteValue(a.hive, a.key, a.name, err);
        }
        case Op::RegDelKey:
        {
            const int ks = I.KeyState(a.hive, a.key);
            if (ks < 0) { err = Fmt("cannot read %s\\%s before deleting it", HiveName(a.hive), a.key.c_str()); return false; }
            if (ks == 0) return true;
            if (j) I.DumpTree(a.hive, a.key, j);
            return I.DeleteTree(a.hive, a.key, err);
        }
        case Op::SvcStart:
        {
            uint32_t prior = 0; bool readable = true;
            if (!I.SvcStart(a.key, prior, readable))
            {
                if (!readable) { err = "cannot read service " + a.key; return false; }
                if (log) log("    (service " + a.key + " is not installed; skipped)");
                return true;
            }
            if (j)
            {
                const bool stopsService = a.stop && (a.num == START_DISABLED || a.num == START_MANUAL);
                j->ServiceStart(a.key, prior, stopsService && prior != START_DISABLED && I.SvcRunning(a.key));
            }
            if (prior == (uint32_t)a.num && !a.stop) return true;
            return I.SvcSet(a.key, (uint32_t)a.num, a.stop, err, log);
        }
        case Op::SvcDelete:
        {
            uint32_t prior = 0; bool readable = true;
            if (!I.SvcStart(a.key, prior, readable)) return true;
            std::wstring backup;
            if (!opt_.sandbox)
            {
                std::wstring dir = BackupDir() + L"\\Services";
                EnsureDir(dir);
                backup = dir + L"\\" + W(a.key) + L"-" + W(NowFileStamp()) + L".reg";
                RunResult rr = xo::Run(SystemExe(L"reg.exe"), L"export \"HKLM\\SYSTEM\\CurrentControlSet\\Services\\" + W(a.key) + L"\" \"" + backup + L"\" /y", 30000);
                if (rr.exitCode != 0 || !FileExists(backup))
                {
                    err = "could not back up the service's registry key, so it was not deleted";
                    return false;
                }
            }
            if (j) j->ServiceDeleted(a.key, backup);
            return I.SvcDelete(a.key, err);
        }
        case Op::TaskEnable:
        case Op::TaskDisable:
        {
            int s = I.TaskState(a.key);
            if (s == -1) { if (log) log("    (task " + a.key + " is not present; skipped)"); return true; }
            if (s == -2) { err = "cannot read task " + a.key; return false; }
            if (j) j->TaskEnabled(a.key, s == 1);
            return I.TaskSetEnabled(a.key, a.op == Op::TaskEnable, err);
        }
        case Op::TaskDelete:
        {
            int s = I.TaskState(a.key);
            if (s == -1) return true;
            if (s == -2) { err = "cannot read task " + a.key; return false; }
            std::wstring xmlFile;
            if (!opt_.sandbox)
            {
                std::wstring xml;
                if (I.TaskXml(a.key, xml))
                {
                    std::wstring dir = BackupDir() + L"\\Tasks";
                    EnsureDir(dir);
                    std::string flat = a.key;
                    std::replace(flat.begin(), flat.end(), '\\', '_');
                    xmlFile = dir + L"\\" + W(flat) + L".xml";
                    std::vector<uint8_t> bytes = { 0xFF, 0xFE };
                    bytes.insert(bytes.end(), (const uint8_t*)xml.data(), (const uint8_t*)(xml.data() + xml.size()));
                    if (!WriteFileBytes(xmlFile, bytes.data(), bytes.size())) xmlFile.clear();
                }
                if (xmlFile.empty()) { err = "could not back up the task, so it was not deleted"; return false; }
            }
            if (j) j->TaskDeleted(a.key, s == 1, xmlFile);
            return I.TaskDelete(a.key, err);
        }
        case Op::AppxRemove:
        {
            if (opt_.sandbox)
            {
                if (j) j->Package(a.key);
                std::string k = a.key;
                if (!k.empty() && k.back() == '*') k.pop_back();
                HKEY root = nullptr;
                std::wstring path = opt_.sandboxKey + L"\\Packages";
                if (RegOpenKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, KEY_ALL_ACCESS, &root) == ERROR_SUCCESS)
                {
                    std::vector<std::wstring> kill;
                    for (DWORD i = 0;; i++)
                    {
                        wchar_t name[256]; DWORD n = 256;
                        if (RegEnumKeyExW(root, i, name, &n, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
                        std::string nm = Lower(U(std::wstring(name, n)));
                        if (nm == Lower(a.key) || (a.key.back() == '*' && nm.compare(0, k.size(), Lower(k)) == 0)) kill.push_back(std::wstring(name, n));
                    }
                    for (auto& n : kill) RegDeleteTreeW(root, n.c_str()), RegDeleteKeyW(root, n.c_str());
                    RegCloseKey(root);
                }
                return true;
            }
            if (pkgOk_ && pkgProvisionedOk_ && !PkgMatch(pkgInstalled_, a.key) && !PkgMatch(pkgProvisioned_, a.key))
            {
                if (log) log("    (" + a.key + " is not installed or provisioned; skipped)");
                return true;
            }
            if (j) j->Package(a.key);
            std::string n = a.key;
            // Force mode: close the package's own running instances first (a running app is the usual
            // reason removal fails). Scoped to processes launched from this package's install folder.
            std::string pre;
            if (applyForce)
            {
                if (log) log("    (force: closing running instances of " + n + " first)");
                pre = "Get-AppxPackage -AllUsers -Name $n | ForEach-Object { $loc=$_.InstallLocation; "
                      "if ($loc) { Get-Process -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith($loc, [System.StringComparison]::OrdinalIgnoreCase) } | Stop-Process -Force -ErrorAction SilentlyContinue } }; "
                      "Start-Sleep -Milliseconds 400; ";
            }
            std::string script =
                "$ErrorActionPreference='Stop'; $n='" + n + "'; $ok=$true; " + pre +
                "Get-AppxPackage -AllUsers -Name $n | ForEach-Object { try { Remove-AppxPackage -Package $_.PackageFullName -AllUsers -ErrorAction Stop } "
                "catch { $ok=$false; Write-Output ('ERR ' + $_.Exception.Message) } }; "
                "Get-AppxProvisionedPackage -Online | Where-Object { $_.DisplayName -like $n } | ForEach-Object { "
                "try { Remove-AppxProvisionedPackage -Online -PackageName $_.PackageName -ErrorAction Stop | Out-Null } "
                "catch { $ok=$false; Write-Output ('ERR ' + $_.Exception.Message) } }; "
                "if (-not $ok) { exit 1 }";
            RunResult r = RunPowerShell(script, 300000, cancel);
            if (!r.started) { err = "could not start PowerShell"; return false; }
            if (r.cancelled) { err = "cancelled"; return false; }
            if (r.timedOut) { err = "removing " + n + " timed out"; return false; }
            if (r.exitCode != 0) { err = "remove " + n + ": " + Clip(Trim(r.output), 300); return false; }
            return true;
        }
        case Op::Cmd:
        {
            if (j) j->Note("ran: " + a.desc);
            if (opt_.sandbox) { if (log) log("    (sandbox: would run " + a.key + " " + a.str + ")"); return true; }
            wchar_t args[4096];
            ExpandEnvironmentStringsW(W(a.str).c_str(), args, (DWORD)std::size(args));
            RunResult r = xo::Run(ResolveProgram(a.key), args, 4u * 3600u * 1000u, cancel);
            if (!r.started) { err = "could not start " + a.key; return false; }
            if (r.cancelled) { err = "cancelled"; return false; }
            if (r.timedOut) { err = a.key + " timed out"; return false; }
            if (r.exitCode != 0) { if (a.blockCode && r.exitCode == (DWORD)a.blockCode) I.blockedByOS = true; err = Fmt("%s exited with %lu: ", a.key.c_str(), (unsigned long)r.exitCode) + Clip(Trim(r.output), 300); return false; }
            return true;
        }
        case Op::PowerShell:
        {
            if (j) j->Note("ran: " + a.desc);
            if (opt_.sandbox) { if (log) log("    (sandbox: would run PowerShell: " + a.desc + ")"); return true; }
            RunResult r = RunPowerShell(a.str, 600000, cancel);
            if (!r.started) { err = "could not start PowerShell"; return false; }
            if (r.cancelled) { err = "cancelled"; return false; }
            if (r.exitCode != 0) { if (a.blockCode && r.exitCode == (DWORD)a.blockCode) I.blockedByOS = true; err = Fmt("PowerShell exited with %lu: ", (unsigned long)r.exitCode) + Clip(Trim(r.output), 300); return false; }
            return true;
        }
        case Op::CreatePerformancePlan:
        {
            if (opt_.sandbox)
            {
                if (I.KeyState(Hive::HKLM, kSandboxPlan) == 1) return true;
                if (!I.Write(Hive::HKLM, kSandboxPlan, "Exists", REG_DWORD, {1, 0, 0, 0}, err)) return false;
                if (j) j->PerformancePlanCreated();
                return true;
            }
            bool exists = false, named = false;
            DWORD code = ReadPerformancePlan(exists, named);
            if (code != ERROR_SUCCESS) { err = "could not read power plans: " + ErrText(code); return false; }
            if (named) return true;
            if (exists) { err = "the XO power plan ID is already in use"; return false; }
            if (IsModernStandby())
            {
                I.blockedByOS = true;
                err = "Windows only allows Balanced-derived plans on Modern Standby devices";
                return false;
            }

            GUID id = kXoPerformance;
            GUID* destination = &id;
            code = PowerDuplicateScheme(nullptr, &kWindowsPerformance, &destination);
            if (code == ERROR_ALREADY_EXISTS)
            {
                if (ReadPerformancePlan(exists, named) == ERROR_SUCCESS && named) return true;
            }
            if (code != ERROR_SUCCESS) { err = "could not copy High performance: " + ErrText(code); return false; }

            auto displayName = std::to_array(kPerformanceName);
            code = PowerWriteFriendlyName(nullptr, &kXoPerformance, nullptr, nullptr,
                                          reinterpret_cast<UCHAR*>(displayName.data()), sizeof(kPerformanceName));
            if (code != ERROR_SUCCESS)
            {
                err = "could not name the XO power plan: " + ErrText(code);
                const DWORD cleanup = PowerDeleteScheme(nullptr, &kXoPerformance);
                if (cleanup != ERROR_SUCCESS) err += "; could not remove the incomplete plan: " + ErrText(cleanup);
                return false;
            }
            if (j) j->PerformancePlanCreated();
            return true;
        }
        case Op::ProbeWof:
        case Op::ProbeFileAbsent:
        case Op::ProbeHibernate:
            return true;    // probes are never executed
        }
        return true;
    }

    // ---- undo primitives ----------------------------------------------------------------------
    bool Engine::RestoreRegValue(Hive h, const std::string& key, const std::string& name, uint32_t type, const std::vector<uint8_t>& data, std::string& err)
    {
        return impl_->Write(h, key, name, type, data, err);
    }

    bool Engine::UndoPerformancePlan(std::string& err)
    {
        if (opt_.sandbox) return impl_->DeleteTree(Hive::HKLM, kSandboxPlan, err);

        bool exists = false, named = false;
        DWORD code = ReadPerformancePlan(exists, named);
        if (code != ERROR_SUCCESS) { err = "could not read power plans: " + ErrText(code); return false; }
        if (!exists) return true;
        if (!named) { err = "the XO power plan was renamed; XO will leave it in place"; return false; }

        GUID* active = nullptr;
        code = PowerGetActiveScheme(nullptr, &active);
        if (code != ERROR_SUCCESS) { err = "could not identify the active power plan: " + ErrText(code); return false; }
        const bool isActive = IsEqualGUID(*active, kXoPerformance);
        LocalFree(active);
        if (isActive) { err = "select another power plan before undoing XO High Performance"; return false; }

        code = PowerDeleteScheme(nullptr, &kXoPerformance);
        if (code == ERROR_SUCCESS) return true;
        err = "could not remove the XO power plan: " + ErrText(code);
        return false;
    }

    bool Engine::RestoreRegAbsent(Hive h, const std::string& key, const std::string& name, const std::string& topCreated, std::string& err)
    {
        if (!impl_->DeleteValue(h, key, name, err)) return false;
        // Remove the keys XO created for this value (leaf first), but only while they are empty.
        if (topCreated.empty() || key.compare(0, topCreated.size(), topCreated) != 0) return true;
        std::string cur = key;
        for (;;)
        {
            if (!impl_->KeyExists(h, cur) || !impl_->IsEmptyKey(h, cur)) break;
            std::string e2;
            if (!impl_->DeleteTree(h, cur, e2)) break;
            if (cur.size() <= topCreated.size()) break;
            size_t p = cur.find_last_of('\\');
            if (p == std::string::npos) break;
            cur = cur.substr(0, p);
        }
        return true;
    }

    bool Engine::RestoreRegKeyAbsent(Hive h, const std::string& key, std::string& err)
    {
        // Remove keys XO created, from the leaf up, as long as they are empty.
        if (!impl_->KeyExists(h, key)) return true;
        if (!impl_->IsEmptyKey(h, key)) return true;
        return impl_->DeleteTree(h, key, err);
    }

    bool Engine::RestoreServiceStart(const std::string& name, uint32_t start, std::string& err, bool wasRunning)
    {
        uint32_t cur = 0; bool readable = true;
        if (!impl_->SvcStart(name, cur, readable))
        {
            if (!readable) { err = "cannot read service " + name; return false; }
            return true;   // gone: nothing to restore
        }
        if (cur != start && !impl_->SvcSet(name, start, false, err, nullptr)) return false;
        return !wasRunning || impl_->SvcRunning(name) || impl_->StartStoppedService(name, err);
    }

    bool Engine::RestoreTaskEnabled(const std::string& path, bool enabled, std::string& err)
    {
        return impl_->TaskSetEnabled(path, enabled, err);
    }

    bool Engine::LastActionBlockedByOS() const { return impl_->blockedByOS; }

    bool Engine::RestoreTaskXml(const std::string& path, const std::wstring& xmlFile, std::string& err)
    {
        if (opt_.sandbox)
        {
            DWORD t = REG_DWORD;
            Action a; a.type = RegType::Dword; a.num = 1;
            return impl_->Write(Hive::HKLM, impl_->TaskKey(path), "Enabled", REG_DWORD, EncodeValue(a, t), err);
        }
        if (xmlFile.empty() || !FileExists(xmlFile)) { err = "no backup of task " + path; return false; }
        if (Sys().elevated && !TrustedOwner(xmlFile)) { err = "task backup " + U(xmlFile) + " is not owned by Administrators; refusing to register it"; return false; }
        RunResult r = xo::Run(SystemExe(L"schtasks.exe"), L"/Create /TN \"\\" + W(path) + L"\" /XML \"" + xmlFile + L"\" /F", 60000);
        if (r.exitCode != 0) { err = "schtasks /Create failed: " + Clip(Trim(r.output), 200); return false; }
        return true;
    }

    // ---- helpers ------------------------------------------------------------------------------
    std::vector<Action> Engine::RevertActions(const Tweak& t)
    {
        if (!t.revert.empty() || !(t.flags & F_REVERT_DELETES)) return t.revert;
        std::vector<Action> out;
        for (const Action& a : t.apply)
            if (a.op == Op::RegSet)
            {
                Action d; d.op = Op::RegDel; d.hive = a.hive; d.key = a.key; d.name = a.name;
                out.push_back(d);
            }
        return out;
    }

    bool Engine::NeedsAdmin(const Tweak& t)
    {
        auto check = [](const std::vector<Action>& v) {
            for (const Action& a : v)
            {
                switch (a.op)
                {
                case Op::RegSet: case Op::RegDel: case Op::RegDelKey:
                    if (a.hive == Hive::HKLM) return true;
                    break;
                case Op::ProbeWof: case Op::ProbeFileAbsent: case Op::ProbeHibernate:
                    break;
                default:
                    return true;
                }
            }
            return false;
        };
        return check(t.apply) || check(t.revert);
    }

    std::string Engine::Describe(const Action& a)
    {
        auto regPath = [&]() { return std::string(HiveName(a.hive)) + "\\" + a.key; };
        switch (a.op)
        {
        case Op::RegSet:
        {
            const char* tn = "DWORD";
            std::string v;
            switch (a.type)
            {
            case RegType::Dword: tn = "DWORD"; v = std::to_string((uint32_t)a.num); break;
            case RegType::Qword: tn = "QWORD"; v = std::to_string(a.num); break;
            case RegType::Sz: tn = "SZ"; v = "\"" + a.str + "\""; break;
            case RegType::ExpandSz: tn = "EXPAND_SZ"; v = "\"" + a.str + "\""; break;
            case RegType::MultiSz: { tn = "MULTI_SZ"; std::string s = a.str; std::replace(s.begin(), s.end(), '\n', ','); v = "[" + s + "]"; break; }
            case RegType::Binary: tn = "BINARY"; v = "hex:" + a.str; break;
            }
            return regPath() + "\\" + (a.name.empty() ? "(Default)" : a.name) + " = " + v + " (" + tn + ")";
        }
        case Op::RegDel: return "Delete value " + regPath() + "\\" + (a.name.empty() ? "(Default)" : a.name);
        case Op::RegDelKey: return "Delete key " + regPath();
        case Op::SvcStart:
        {
            static const char* names[] = { "Boot", "System", "Automatic", "Manual", "Disabled" };
            return "Service " + a.key + " \xE2\x86\x92 " + (a.num <= 4 ? names[a.num] : "?") + (a.stop ? " (stop now)" : "");
        }
        case Op::SvcDelete: return "Delete service " + a.key + " (registry backup kept)";
        case Op::TaskEnable: return "Enable task \\" + a.key;
        case Op::TaskDisable: return "Disable task \\" + a.key;
        case Op::TaskDelete: return "Delete task \\" + a.key + " (XML backup kept)";
        case Op::AppxRemove: return "Remove app package " + a.key + " (all users, deprovisioned)";
        case Op::Cmd: return a.desc + "  [" + a.key + (a.str.empty() ? "" : " " + a.str) + "]";
        case Op::PowerShell: return a.desc + "  [PowerShell]";
        case Op::CreatePerformancePlan: return "Add the XO High Performance plan to Windows Power Options";
        case Op::ProbeWof: return "Check " + a.key + " is compressed";
        case Op::ProbeFileAbsent: return "Check " + a.key + " is gone";
        case Op::ProbeHibernate: return std::string("Check hibernation is ") + (a.num ? "on" : "off");
        }
        return {};
    }

    // ---- system helpers -----------------------------------------------------------------------
    bool Engine::CreateRestorePoint(const std::string& description, std::string& err)
    {
        if (opt_.sandbox) return true;
        // Windows silently skips restore points made within 24 h of the last one unless this is 0.
        const char* srKey = "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\SystemRestore";
        RegData prior;
        RegRead had = impl_->Read(Hive::HKLM, srKey, "SystemRestorePointCreationFrequency", prior);
        {
            Action a; a.type = RegType::Dword; a.num = 0;
            DWORD t = 0; std::string e2;
            impl_->Write(Hive::HKLM, srKey, "SystemRestorePointCreationFrequency", REG_DWORD, EncodeValue(a, t), e2);
        }
        auto attempt = [&](STATEMGRSTATUS& st) {
            RESTOREPOINTINFOW ri{};
            ri.dwEventType = BEGIN_SYSTEM_CHANGE;
            ri.dwRestorePtType = MODIFY_SETTINGS;
            std::wstring d = W(description);
            wcsncpy_s(ri.szDescription, d.c_str(), _TRUNCATE);
            if (!SRSetRestorePointW(&ri, &st) || st.nStatus != ERROR_SUCCESS) return false;
            ri.dwEventType = END_SYSTEM_CHANGE;
            ri.llSequenceNumber = st.llSequenceNumber;
            return SRSetRestorePointW(&ri, &st) && st.nStatus == ERROR_SUCCESS;
        };
        STATEMGRSTATUS st{};
        bool ok = attempt(st);
        // System Protection off (common on trimmed images such as X-Lite): XO does not turn it on by itself,
        // because that reserves disk space and is a system change nobody asked for.
        if (!ok) err = st.nStatus == ERROR_SERVICE_DISABLED ? "System Restore is turned off on this PC (turn on System Protection for drive C: to get restore points)" : ErrText(st.nStatus);

        std::string e3;
        if (had == RegRead::Ok) impl_->Write(Hive::HKLM, srKey, "SystemRestorePointCreationFrequency", prior.type, prior.bytes, e3);
        else if (had == RegRead::NoValue || had == RegRead::NoKey) impl_->DeleteValue(Hive::HKLM, srKey, "SystemRestorePointCreationFrequency", e3);
        return ok;
    }

    bool Engine::SetWallpaper(const std::wstring& path, std::string& err)
    {
        if (opt_.sandbox) return true;
        if (!Sys().otherAccount &&
            SystemParametersInfoW(SPI_SETDESKWALLPAPER, 0, const_cast<wchar_t*>(path.c_str()), SPIF_UPDATEINIFILE | SPIF_SENDCHANGE))
            return true;
        err = "Windows could not set the desktop wallpaper for this session";
        return false;
    }

    bool Engine::ReloadCursors(std::string& err)
    {
        if (opt_.sandbox || (!Sys().otherAccount && SystemParametersInfoW(SPI_SETCURSORS, 0, nullptr, SPIF_SENDCHANGE))) return true;
        err = "Windows could not reload the pointer scheme for this session";
        return false;
    }

    void Engine::BroadcastSettingsChange()
    {
        if (opt_.sandbox) return;
        const wchar_t* areas[] = { L"Policy", L"ImmersiveColorSet", L"TraySettings", L"Environment", nullptr };
        for (const wchar_t* area : areas)
            SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)area, SMTO_ABORTIFHUNG, 800, nullptr);
        SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    }

    bool Engine::RestartExplorer(std::string& err)
    {
        if (opt_.sandbox) return true;
        HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
        if (tray)
        {
            DWORD pid = 0;
            GetWindowThreadProcessId(tray, &pid);
            HANDLE p = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid);
            if (!p) { err = "cannot stop Explorer: " + ErrText(GetLastError()); return false; }
            TerminateProcess(p, 1);
            WaitForSingleObject(p, 5000);
            CloseHandle(p);
        }
        // Windows restarts the shell by itself (AutoRestartShell); start it only if that did not happen.
        for (int i = 0; i < 40; i++)
        {
            Sleep(150);
            if (FindWindowW(L"Shell_TrayWnd", nullptr)) return true;
        }
        // Windows did not restart the shell. Start it with the token of an unelevated process in this
        // session (never with XO's own token: an elevated shell would run everything without UAC).
        wchar_t win[MAX_PATH];
        GetWindowsDirectoryW(win, MAX_PATH);
        std::wstring exe = std::wstring(win) + L"\\explorer.exe";
        if (!Sys().elevated)
        {
            STARTUPINFOW si{ sizeof(si) };
            PROCESS_INFORMATION pi{};
            if (!CreateProcessW(exe.c_str(), nullptr, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
            { err = "cannot start Explorer: " + ErrText(GetLastError()); return false; }
            CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
            return true;
        }
        HANDLE dup = nullptr;
        {
            DWORD session = 0;
            ProcessIdToSessionId(GetCurrentProcessId(), &session);
            HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
            PROCESSENTRY32W pe{ sizeof(pe) };
            for (BOOL more = Process32FirstW(snap, &pe); more && !dup; more = Process32NextW(snap, &pe))
            {
                if (_wcsicmp(pe.szExeFile, L"sihost.exe") != 0 && _wcsicmp(pe.szExeFile, L"ctfmon.exe") != 0 && _wcsicmp(pe.szExeFile, L"RuntimeBroker.exe") != 0) continue;
                DWORD ps = 0;
                if (!ProcessIdToSessionId(pe.th32ProcessID, &ps) || ps != session) continue;
                HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
                if (!proc) continue;
                HANDLE tok = nullptr;
                if (OpenProcessToken(proc, TOKEN_DUPLICATE | TOKEN_QUERY | TOKEN_ASSIGN_PRIMARY, &tok))
                {
                    TOKEN_ELEVATION el{}; DWORD sz = 0;
                    if (GetTokenInformation(tok, TokenElevation, &el, sizeof(el), &sz) && !el.TokenIsElevated)
                        DuplicateTokenEx(tok, TOKEN_ALL_ACCESS, nullptr, SecurityImpersonation, TokenPrimary, &dup);
                    CloseHandle(tok);
                }
                CloseHandle(proc);
            }
            if (snap != INVALID_HANDLE_VALUE) CloseHandle(snap);
        }
        if (!dup) { err = "Explorer did not come back on its own; start it from Task Manager (File > Run new task > explorer)"; return false; }
        STARTUPINFOW si{ sizeof(si) };
        PROCESS_INFORMATION pi{};
        BOOL ok = CreateProcessWithTokenW(dup, 0, exe.c_str(), nullptr, 0, nullptr, nullptr, &si, &pi);
        const DWORD ec = GetLastError();
        CloseHandle(dup);
        if (!ok) { err = "cannot start Explorer: " + ErrText(ec); return false; }
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return true;
    }
}
