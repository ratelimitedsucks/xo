#include "bench.h"
#include "sysinfo.h"
#include "util.h"

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <psapi.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <taskschd.h>
#include <winevt.h>
#include <shlobj.h>
#include <timeapi.h>
#include <d3d11.h>
#include <d3dcompiler.h>

#include <algorithm>
#include <cmath>
#include <cwchar>
#include <map>
#include <string_view>

#pragma comment(lib, "pdh.lib")
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "wevtapi.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")

namespace xo::bench
{
    // ===========================================================================================
    // Metric definitions
    // ===========================================================================================
    const std::vector<MetricDef>& Defs()
    {
        static const std::vector<MetricDef> d = {
            // id                label                                  unit      group                     lower  minAbs  minPct dec
            { "cpu_idle_avg",   "CPU use at idle",                      "%",      "Background activity",    true,  0.5,    15,   1 },
            { "cpu_idle_peak",  "Biggest CPU spike at idle",            "%",      "Background activity",    true,  3.0,    15,   0 },
            { "cpu_spikes",     "CPU spikes over 10% per minute",       "/min",   "Background activity",    true,  1.0,    20,   1 },
            { "dpc_time",       "Driver (DPC + interrupt) time",        "%",      "Background activity",    true,  0.1,    20,   2 },
            { "ctx_switches",   "Context switches",                     "/s",     "Background activity",    true,  300,    10,   0 },
            { "disk_busy",      "Disk busy at idle",                    "%",      "Background activity",    true,  0.5,    20,   1 },
            { "disk_kbps",      "Disk traffic at idle",                 "KB/s",   "Background activity",    true,  25,     20,   0 },
            { "net_kb_min",     "Network traffic at idle",              "KB/min", "Background activity",    true,  25,     20,   0 },
            { "tcp_conns",      "Open network connections",             "",       "Background activity",    true,  2,      10,   0 },
            { "processes",      "Running processes",                    "",       "Processes & services",   true,  3,      5,    0 },
            { "services",       "Running services",                     "",       "Processes & services",   true,  2,      5,    0 },
            { "threads",        "Threads",                              "",       "Processes & services",   true,  60,     5,    0 },
            { "handles",        "Handles",                              "",       "Processes & services",   true,  1500,   5,    0 },
            { "tasks_enabled",  "Enabled scheduled tasks",              "",       "Processes & services",   true,  2,      0,    0 },
            { "startup_items",  "Programs starting at sign-in",         "",       "Processes & services",   true,  1,      0,    0 },
            { "ram_used_mb",    "RAM in use at idle",                   "MB",     "Memory",                 true,  60,     3,    0 },
            { "commit_mb",      "Memory committed",                     "MB",     "Memory",                 true,  60,     3,    0 },
            { "launch_ms",      "Program start time",                   "ms",     "Responsiveness",         true,  2,      10,   1 },
            { "fileio_ms",      "Writing 400 small files",              "ms",     "Responsiveness",         true,  15,     10,   0 },
            { "boot_s",         "Last boot time",                       "s",      "Responsiveness",         true,  1.0,    8,    1 },
            { "fps_avg",        "Average FPS",                          "fps",    "Frame rate",             false, 1.0,    2,    0 },
            { "fps_low1",       "1% low FPS",                           "fps",    "Frame rate",             false, 1.0,    3,    0 },
            { "fps_low01",      "0.1% low FPS",                         "fps",    "Frame rate",             false, 1.0,    5,    0 },
            { "frame_jitter",   "Frame-time variation",                 "ms",     "Frame rate",             true,  0.05,   10,   2 },
            { "stutters",       "Stutters per minute",                  "/min",   "Frame rate",             true,  1.0,    20,   1 },
            { "c_free_gb",      "Free space on C:",                     "GB",     "Storage",                false, 0.3,    0,    1 },
            { "hiberfil_gb",    "Hibernation file",                     "GB",     "Storage",                true,  0.1,    0,    1 },
            { "pagefile_gb",    "Page file",                            "GB",     "Storage",                true,  0.1,    0,    1 },
        };
        return d;
    }

    const MetricDef* Def(const std::string& id)
    {
        for (const MetricDef& d : Defs()) if (id == d.id) return &d;
        return nullptr;
    }

    const Metric* Snapshot::Find(const std::string& id) const
    {
        for (const Metric& m : metrics) if (m.id == id) return &m;
        return nullptr;
    }

    std::string FormatValue(const MetricDef& d, double v)
    {
        std::string s = Fmt("%.*f", d.decimals, v);
        if (d.decimals == 0 && fabs(v) >= 10000) s = Fmt("%.0f", v);
        if (*d.unit) s += (d.unit[0] == '%' || d.unit[0] == '/') ? d.unit : std::string(" ") + d.unit;
        return s;
    }

    // ===========================================================================================
    // Probes
    // ===========================================================================================
    namespace
    {
        uint64_t FT(const FILETIME& f) { return ((uint64_t)f.dwHighDateTime << 32) | f.dwLowDateTime; }

        struct CpuSampler
        {
            uint64_t idle = 0, kernel = 0, user = 0;
            void Reset() { FILETIME i, k, u; GetSystemTimes(&i, &k, &u); idle = FT(i); kernel = FT(k); user = FT(u); }
            // busy % since the last call
            float Sample()
            {
                FILETIME i, k, u;
                GetSystemTimes(&i, &k, &u);
                const uint64_t di = FT(i) - idle, dk = FT(k) - kernel, du = FT(u) - user;
                idle = FT(i); kernel = FT(k); user = FT(u);
                const uint64_t total = dk + du;   // kernel includes idle
                if (!total) return 0;
                return (float)(100.0 * (double)(total - di) / (double)total);
            }
        };

        bool Cancelled(const Options& o) { return o.cancel && o.cancel->load(); }

        double Median(std::vector<double> v)
        {
            if (v.empty()) return 0;
            std::sort(v.begin(), v.end());
            const size_t n = v.size();
            return n % 2 ? v[n / 2] : (v[n / 2 - 1] + v[n / 2]) * 0.5;
        }

        // ---- PDH (English counter names, so it works on every display language) ----------------
        struct Pdh
        {
            PDH_HQUERY q = nullptr;
            PDH_HCOUNTER dpc = nullptr, intr = nullptr, ctx = nullptr, diskBytes = nullptr, diskIdle = nullptr;
            bool ok = false;
            Pdh()
            {
                if (PdhOpenQueryW(nullptr, 0, &q) != ERROR_SUCCESS) return;
                PdhAddEnglishCounterW(q, L"\\Processor(_Total)\\% DPC Time", 0, &dpc);
                PdhAddEnglishCounterW(q, L"\\Processor(_Total)\\% Interrupt Time", 0, &intr);
                PdhAddEnglishCounterW(q, L"\\System\\Context Switches/sec", 0, &ctx);
                PdhAddEnglishCounterW(q, L"\\PhysicalDisk(_Total)\\Disk Bytes/sec", 0, &diskBytes);
                PdhAddEnglishCounterW(q, L"\\PhysicalDisk(_Total)\\% Idle Time", 0, &diskIdle);
                ok = PdhCollectQueryData(q) == ERROR_SUCCESS;
            }
            ~Pdh() { if (q) PdhCloseQuery(q); }
            static bool Get(PDH_HCOUNTER c, double& out)
            {
                if (!c) return false;
                PDH_FMT_COUNTERVALUE v{};
                if (PdhGetFormattedCounterValue(c, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, nullptr, &v) != ERROR_SUCCESS) return false;
                if (v.CStatus != PDH_CSTATUS_VALID_DATA && v.CStatus != PDH_CSTATUS_NEW_DATA) return false;
                out = v.doubleValue;
                return true;
            }
        };

        // ---- network bytes on physical interfaces ----------------------------------------------
        bool NetBytes(uint64_t& in, uint64_t& out)
        {
            in = out = 0;
            MIB_IF_TABLE2* t = nullptr;
            if (GetIfTable2(&t) != NO_ERROR) return false;
            for (ULONG i = 0; i < t->NumEntries; i++)
            {
                const MIB_IF_ROW2& r = t->Table[i];
                if (!r.InterfaceAndOperStatusFlags.HardwareInterface || r.OperStatus != IfOperStatusUp) continue;
                if (r.Type == IF_TYPE_SOFTWARE_LOOPBACK || r.Type == IF_TYPE_TUNNEL) continue;
                in += r.InOctets;
                out += r.OutOctets;
            }
            FreeMibTable(t);
            return true;
        }

        int TcpEstablished()
        {
            DWORD size = 0;
            GetExtendedTcpTable(nullptr, &size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_CONNECTIONS, 0);
            std::vector<uint8_t> buf(size + 4096);
            size = (DWORD)buf.size();
            int n = 0;
            if (GetExtendedTcpTable(buf.data(), &size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_CONNECTIONS, 0) == NO_ERROR)
            {
                auto* t = (MIB_TCPTABLE_OWNER_PID*)buf.data();
                for (DWORD i = 0; i < t->dwNumEntries; i++)
                    if (t->table[i].dwState == MIB_TCP_STATE_ESTAB && t->table[i].dwRemoteAddr != htonl(INADDR_LOOPBACK)) n++;
            }
            size = 0;
            GetExtendedTcpTable(nullptr, &size, FALSE, AF_INET6, TCP_TABLE_OWNER_PID_CONNECTIONS, 0);
            buf.assign(size + 4096, 0);
            size = (DWORD)buf.size();
            if (GetExtendedTcpTable(buf.data(), &size, FALSE, AF_INET6, TCP_TABLE_OWNER_PID_CONNECTIONS, 0) == NO_ERROR)
            {
                auto* t = (MIB_TCP6TABLE_OWNER_PID*)buf.data();
                static const uint8_t loop6[16] = { 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1 };
                for (DWORD i = 0; i < t->dwNumEntries; i++)
                    if (t->table[i].dwState == MIB_TCP_STATE_ESTAB && memcmp(t->table[i].ucRemoteAddr, loop6, 16) != 0) n++;
            }
            return n;
        }

        int RunningServices()
        {
            SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ENUMERATE_SERVICE);
            if (!scm) return -1;
            DWORD needed = 0, count = 0, resume = 0;
            EnumServicesStatusExW(scm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_ACTIVE, nullptr, 0, &needed, &count, &resume, nullptr);
            std::vector<uint8_t> buf(needed + 1024);
            int total = 0;
            resume = 0;
            for (;;)
            {
                BOOL ok = EnumServicesStatusExW(scm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_ACTIVE, buf.data(), (DWORD)buf.size(), &needed, &count, &resume, nullptr);
                total += (int)count;
                if (ok || GetLastError() != ERROR_MORE_DATA) break;
                buf.resize(needed + 1024);
            }
            CloseServiceHandle(scm);
            return total;
        }

        void CountTasks(ITaskFolder* f, int& enabled)
        {
            IRegisteredTaskCollection* tasks = nullptr;
            if (SUCCEEDED(f->GetTasks(TASK_ENUM_HIDDEN, &tasks)) && tasks)
            {
                LONG n = 0;
                tasks->get_Count(&n);
                for (LONG i = 1; i <= n; i++)
                {
                    VARIANT idx; VariantInit(&idx); idx.vt = VT_I4; idx.lVal = i;
                    IRegisteredTask* t = nullptr;
                    if (SUCCEEDED(tasks->get_Item(idx, &t)) && t)
                    {
                        VARIANT_BOOL en = VARIANT_FALSE;
                        if (SUCCEEDED(t->get_Enabled(&en)) && en) enabled++;
                        t->Release();
                    }
                }
                tasks->Release();
            }
            ITaskFolderCollection* subs = nullptr;
            if (SUCCEEDED(f->GetFolders(0, &subs)) && subs)
            {
                LONG n = 0;
                subs->get_Count(&n);
                for (LONG i = 1; i <= n; i++)
                {
                    VARIANT idx; VariantInit(&idx); idx.vt = VT_I4; idx.lVal = i;
                    ITaskFolder* s = nullptr;
                    if (SUCCEEDED(subs->get_Item(idx, &s)) && s) { CountTasks(s, enabled); s->Release(); }
                }
                subs->Release();
            }
        }

        int EnabledTasks()
        {
            ITaskService* ts = nullptr;
            if (FAILED(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_ITaskService, (void**)&ts))) return -1;
            VARIANT e; VariantInit(&e);
            int enabled = 0;
            ITaskFolder* root = nullptr;
            BSTR r = SysAllocString(L"\\");
            if (SUCCEEDED(ts->Connect(e, e, e, e)) && SUCCEEDED(ts->GetFolder(r, &root)) && root) { CountTasks(root, enabled); root->Release(); }
            else enabled = -1;
            SysFreeString(r);
            ts->Release();
            return enabled;
        }

        int StartupItems()
        {
            int n = 0;
            struct Src { HKEY root; const wchar_t* run; const wchar_t* approved; } srcs[] = {
                { HKEY_CURRENT_USER,  L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run" },
                { HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run" },
                { HKEY_LOCAL_MACHINE, L"Software\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Run", L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run32" },
            };
            for (const Src& s : srcs)
            {
                HKEY k = nullptr;
                if (RegOpenKeyExW(s.root, s.run, 0, KEY_READ | KEY_WOW64_64KEY, &k) != ERROR_SUCCESS) continue;
                HKEY ap = nullptr;
                RegOpenKeyExW(s.root, s.approved, 0, KEY_READ | KEY_WOW64_64KEY, &ap);
                for (DWORD i = 0;; i++)
                {
                    wchar_t name[512]; DWORD nl = 512;
                    if (RegEnumValueW(k, i, name, &nl, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
                    bool disabled = false;
                    if (ap)
                    {
                        BYTE b[16]; DWORD bs = sizeof(b), type = 0;
                        if (RegQueryValueExW(ap, name, nullptr, &type, b, &bs) == ERROR_SUCCESS && type == REG_BINARY && bs >= 1) disabled = (b[0] & 1) != 0;
                    }
                    if (!disabled) n++;
                }
                if (ap) RegCloseKey(ap);
                RegCloseKey(k);
            }
            // per-user Startup folder
            wchar_t* p = nullptr;
            if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Startup, 0, nullptr, &p)) && p)
            {
                WIN32_FIND_DATAW fd;
                HANDLE h = FindFirstFileW((std::wstring(p) + L"\\*.lnk").c_str(), &fd);
                if (h != INVALID_HANDLE_VALUE) { do n++; while (FindNextFileW(h, &fd)); FindClose(h); }
                CoTaskMemFree(p);
            }
            return n;
        }

        double FileGB(const wchar_t* path)
        {
            WIN32_FIND_DATAW fd;
            HANDLE h = FindFirstFileW(path, &fd);
            if (h == INVALID_HANDLE_VALUE) return 0;
            FindClose(h);
            return (double)(((uint64_t)fd.nFileSizeHigh << 32) | fd.nFileSizeLow) / (1024.0 * 1024.0 * 1024.0);
        }

        // Last boot duration from Windows' own boot performance log (needs administrator to read).
        bool LastBootSeconds(double& secs, std::string& note)
        {
            EVT_HANDLE q = EvtQuery(nullptr, L"Microsoft-Windows-Diagnostics-Performance/Operational", L"*[System[(EventID=100)]]",
                                    EvtQueryChannelPath | EvtQueryReverseDirection);
            if (!q) { note = GetLastError() == ERROR_ACCESS_DENIED ? "needs administrator" : "boot log not available"; return false; }
            EVT_HANDLE ev = nullptr; DWORD got = 0;
            bool ok = false;
            if (EvtNext(q, 1, &ev, 2000, 0, &got) && got == 1)
            {
                LPCWSTR paths[] = { L"Event/EventData/Data[@Name='BootTime']" };
                EVT_HANDLE ctx = EvtCreateRenderContext(1, paths, EvtRenderContextValues);
                if (ctx)
                {
                    DWORD used = 0, props = 0;
                    std::vector<uint8_t> buf(256);
                    if (!EvtRender(ctx, ev, EvtRenderEventValues, (DWORD)buf.size(), buf.data(), &used, &props) && GetLastError() == ERROR_INSUFFICIENT_BUFFER)
                    {
                        buf.resize(used);
                        EvtRender(ctx, ev, EvtRenderEventValues, (DWORD)buf.size(), buf.data(), &used, &props);
                    }
                    auto* v = (EVT_VARIANT*)buf.data();
                    if (props >= 1)
                    {
                        uint64_t ms = 0;
                        if (v[0].Type == EvtVarTypeUInt32) ms = v[0].UInt32Val;
                        else if (v[0].Type == EvtVarTypeUInt64) ms = v[0].UInt64Val;
                        if (ms) { secs = (double)ms / 1000.0; ok = true; }
                    }
                    EvtClose(ctx);
                }
                EvtClose(ev);
            }
            if (!ok && note.empty()) note = "no boot record yet";
            EvtClose(q);
            return ok;
        }

        double LaunchMs()
        {
            std::vector<double> t;
            std::wstring cmd = SystemExe(L"cmd.exe");
            for (int i = 0; i < 9; i++)
            {
                LARGE_INTEGER f, a, b;
                QueryPerformanceFrequency(&f);
                QueryPerformanceCounter(&a);
                STARTUPINFOW si{ sizeof(si) };
                PROCESS_INFORMATION pi{};
                std::wstring line = L"\"" + cmd + L"\" /c exit";
                if (!CreateProcessW(cmd.c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return -1;
                WaitForSingleObject(pi.hProcess, 10000);
                QueryPerformanceCounter(&b);
                CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
                if (i > 0) t.push_back((double)(b.QuadPart - a.QuadPart) * 1000.0 / (double)f.QuadPart);   // first run warms caches
            }
            return Median(t);
        }

        double FileIoMs()
        {
            wchar_t tmp[MAX_PATH];
            GetTempPathW(MAX_PATH, tmp);
            std::wstring dir = std::wstring(tmp) + L"XO-bench";
            CreateDirectoryW(dir.c_str(), nullptr);
            static char data[4096];
            for (size_t i = 0; i < sizeof(data); i++) data[i] = (char)('a' + i % 26);
            LARGE_INTEGER f, a, b;
            QueryPerformanceFrequency(&f);
            QueryPerformanceCounter(&a);
            for (int i = 0; i < 400; i++)
            {
                std::wstring p = dir + L"\\f" + std::to_wstring(i) + L".txt";
                HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
                if (h == INVALID_HANDLE_VALUE) continue;
                DWORD w = 0;
                WriteFile(h, data, sizeof(data), &w, nullptr);
                CloseHandle(h);
            }
            for (int i = 0; i < 400; i++) DeleteFileW((dir + L"\\f" + std::to_wstring(i) + L".txt").c_str());
            QueryPerformanceCounter(&b);
            RemoveDirectoryW(dir.c_str());
            return (double)(b.QuadPart - a.QuadPart) * 1000.0 / (double)f.QuadPart;
        }

        // ---- run accumulator: per-metric values across runs ------------------------------------
        struct Acc
        {
            std::map<std::string, std::vector<double>> v;
            std::map<std::string, double> noise;            // within-run noise estimates (half vs half)
            std::map<std::string, std::string> notes;
            void Add(const std::string& id, double x) { v[id].push_back(x); }
            void Noise(const std::string& id, double x) { double& n = noise[id]; n = std::max(n, x); }
            void Note(const std::string& id, const std::string& n) { notes[id] = n; }
            void To(Snapshot& s) const
            {
                for (const MetricDef& d : Defs())
                {
                    Metric m;
                    m.id = d.id;
                    auto it = v.find(d.id);
                    if (it != v.end() && !it->second.empty())
                    {
                        m.available = true;
                        m.value = Median(it->second);
                        auto mm = std::minmax_element(it->second.begin(), it->second.end());
                        m.spread = *mm.second - *mm.first;
                        auto nz = noise.find(d.id);
                        if (nz != noise.end()) m.spread = std::max(m.spread, nz->second);
                    }
                    auto n = notes.find(d.id);
                    if (n != notes.end()) m.note = n->second;
                    s.metrics.push_back(m);
                }
            }
        };

        // ---- idle window ---------------------------------------------------------------------
        bool IdleRun(const Options& o, int run, Acc& acc)
        {
            Pdh pdh;
            CpuSampler cpu; cpu.Reset();
            uint64_t in0 = 0, out0 = 0;
            const bool haveNet = NetBytes(in0, out0);
            double cpuSum = 0, cpuPeak = 0, dpcSum = 0, ctxSum = 0, dbSum = 0, diSum = 0;
            int samples = 0, spikes = 0, pdhSamples = 0;
            const int total = std::max(5, o.idleSeconds);
            // The same sums for each half of the window: their difference is the noise of this run.
            double hc[2] = {}, hd[2] = {}, hx[2] = {}, hb[2] = {}, hi[2] = {}, hpk[2] = {};
            int hn[2] = {}, hp[2] = {}, hs[2] = {};
            for (int sec = 0; sec < total; sec++)
            {
                for (int k = 0; k < 10; k++) { Sleep(100); if (Cancelled(o)) return false; }
                const float c = cpu.Sample();
                const int half = sec * 2 < total ? 0 : 1;
                cpuSum += c; samples++;
                cpuPeak = std::max(cpuPeak, (double)c);
                if (c > 10.0f) spikes++;
                hc[half] += c; hn[half]++; hpk[half] = std::max(hpk[half], (double)c); hs[half] += c > 10.0f;
                if (pdh.ok && PdhCollectQueryData(pdh.q) == ERROR_SUCCESS)
                {
                    double dpc = 0, intr = 0, ctx = 0, db = 0, di = 0;
                    if (Pdh::Get(pdh.dpc, dpc) && Pdh::Get(pdh.intr, intr)) { dpcSum += dpc + intr; hd[half] += dpc + intr; }
                    if (Pdh::Get(pdh.ctx, ctx)) { ctxSum += ctx; hx[half] += ctx; }
                    if (Pdh::Get(pdh.diskBytes, db)) { dbSum += db; hb[half] += db; }
                    if (Pdh::Get(pdh.diskIdle, di)) { diSum += 100.0 - std::min(100.0, di); hi[half] += 100.0 - std::min(100.0, di); }
                    pdhSamples++; hp[half]++;
                }
                if (o.progress) o.progress(-1.0f, Fmt("Measuring idle activity (run %d, %d s left)", run + 1, total - sec - 1), c);
            }
            if (hn[0] && hn[1])
            {
                acc.Noise("cpu_idle_avg", fabs(hc[0] / hn[0] - hc[1] / hn[1]));
                acc.Noise("cpu_idle_peak", fabs(hpk[0] - hpk[1]));
                acc.Noise("cpu_spikes", fabs(hs[0] * 60.0 / hn[0] - hs[1] * 60.0 / hn[1]));
            }
            if (hp[0] && hp[1])
            {
                acc.Noise("dpc_time", fabs(hd[0] / hp[0] - hd[1] / hp[1]));
                acc.Noise("ctx_switches", fabs(hx[0] / hp[0] - hx[1] / hp[1]));
                acc.Noise("disk_kbps", fabs(hb[0] / hp[0] - hb[1] / hp[1]) / 1024.0);
                acc.Noise("disk_busy", fabs(hi[0] / hp[0] - hi[1] / hp[1]));
            }
            acc.Add("cpu_idle_avg", cpuSum / samples);
            acc.Add("cpu_idle_peak", cpuPeak);
            acc.Add("cpu_spikes", spikes * 60.0 / samples);
            if (pdhSamples)
            {
                acc.Add("dpc_time", dpcSum / pdhSamples);
                acc.Add("ctx_switches", ctxSum / pdhSamples);
                acc.Add("disk_kbps", dbSum / pdhSamples / 1024.0);
                acc.Add("disk_busy", diSum / pdhSamples);
            }
            else acc.Note("dpc_time", "performance counters unavailable");
            uint64_t in1 = 0, out1 = 0;
            if (haveNet && NetBytes(in1, out1)) acc.Add("net_kb_min", (double)((in1 - in0) + (out1 - out0)) / 1024.0 * 60.0 / samples);
            acc.Add("tcp_conns", TcpEstablished());

            PERFORMANCE_INFORMATION pi{ sizeof(pi) };
            if (GetPerformanceInfo(&pi, sizeof(pi)))
            {
                acc.Add("processes", pi.ProcessCount);
                acc.Add("threads", pi.ThreadCount);
                acc.Add("handles", pi.HandleCount);
                acc.Add("commit_mb", (double)pi.CommitTotal * pi.PageSize / (1024.0 * 1024.0));
                acc.Add("ram_used_mb", (double)(pi.PhysicalTotal - pi.PhysicalAvailable) * pi.PageSize / (1024.0 * 1024.0));
            }
            const int svc = RunningServices();
            if (svc >= 0) acc.Add("services", svc);
            acc.Add("launch_ms", LaunchMs());
            acc.Add("fileio_ms", FileIoMs());
            return true;
        }

        bool WaitForIdle(const Options& o, bool& settled)
        {
            settled = false;
            CpuSampler cpu; cpu.Reset();
            int calm = 0;
            for (int sec = 0; sec < 180; sec++)
            {
                for (int k = 0; k < 10; k++) { Sleep(100); if (Cancelled(o)) return false; }
                const float c = cpu.Sample();
                calm = c < 12.0f ? calm + 1 : 0;
                if (o.progress) o.progress(-1.0f, Fmt("Waiting for Windows to settle (%d s, CPU %.0f%%)", sec + 1, c), c);
                if (calm >= 6) { settled = true; return true; }
            }
            return true;   // never fully idle: measure anyway, flagged as not settled
        }
    }

    // ===========================================================================================
    // Frame-rate stress test: instanced cubes + per-pixel ALU work + a CPU "game update" each frame,
    // rendered off-screen and timed to GPU completion (no vsync), so background interference shows as
    // lower lows and stutters.
    // ===========================================================================================
    namespace
    {
        const char* kShader = R"HLSL(
cbuffer C : register(b0) { float4x4 vp; float t; float load; float2 pad; };
struct VSO { float4 pos : SV_Position; float3 n : NORMAL; float3 c : COLOR; };
static const float3 corners[8] = { float3(-1,-1,-1), float3(1,-1,-1), float3(1,1,-1), float3(-1,1,-1),
                                   float3(-1,-1,1),  float3(1,-1,1),  float3(1,1,1),  float3(-1,1,1) };
static const uint idx[36] = { 0,2,1,0,3,2, 4,5,6,4,6,7, 0,1,5,0,5,4, 3,7,6,3,6,2, 0,4,7,0,7,3, 1,2,6,1,6,5 };
static const float3 normals[6] = { float3(0,0,-1), float3(0,0,1), float3(0,-1,0), float3(0,1,0), float3(-1,0,0), float3(1,0,0) };
VSO vs(uint vid : SV_VertexID, uint iid : SV_InstanceID)
{
    const uint side = XO_GRID_SIDE;
    float x = (float)(iid % side) - side * 0.5;
    float z = (float)(iid / side) - side * 0.5;
    float y = sin(t * 1.3 + x * 0.21) * cos(t * 0.9 + z * 0.17) * 3.0;
    float a = t + iid * 0.37;
    float s = sin(a), c = cos(a);
    float3 p = corners[idx[vid]] * 0.38;
    p = float3(p.x * c - p.z * s, p.y, p.x * s + p.z * c);
    float3 n = normals[vid / 6];
    n = float3(n.x * c - n.z * s, n.y, n.x * s + n.z * c);
    VSO o;
    o.pos = mul(float4(p + float3(x * 1.1, y, z * 1.1), 1), vp);
    o.n = n;
    o.c = 0.5 + 0.5 * float3(sin(iid * 0.11), sin(iid * 0.07 + 2.0), sin(iid * 0.05 + 4.0));
    return o;
}
float4 ps(VSO i) : SV_Target
{
    float3 l = normalize(float3(0.4, 1.0, 0.3));
    float d = saturate(dot(normalize(i.n), l)) * 0.8 + 0.2;
    float3 col = i.c * d;
    float acc = 0;
    [loop] for (int k = 0; k < (int)load; k++) acc += sin(i.pos.x * 0.013 * k + t) * cos(i.pos.y * 0.017 * k);
    return float4(col + acc * 0.002, 1);
}
)HLSL";

        struct Mat { float m[16]; };
        Mat Mul(const Mat& a, const Mat& b)
        {
            Mat r{};
            for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++)
            {
                float s = 0;
                for (int k = 0; k < 4; k++) s += a.m[i * 4 + k] * b.m[k * 4 + j];
                r.m[i * 4 + j] = s;
            }
            return r;
        }
        Mat LookAt(float ex, float ey, float ez, float tx, float ty, float tz)
        {
            float zx = tx - ex, zy = ty - ey, zz = tz - ez;
            float l = sqrtf(zx * zx + zy * zy + zz * zz); zx /= l; zy /= l; zz /= l;
            float xx = zz, xy = 0, xz = -zx;                // cross(up(0,1,0), z)
            l = sqrtf(xx * xx + xz * xz); xx /= l; xz /= l;
            float yx = zy * xz - zz * xy, yy = zz * xx - zx * xz, yz = zx * xy - zy * xx;
            Mat m = { { xx, yx, zx, 0, xy, yy, zy, 0, xz, yz, zz, 0,
                        -(xx * ex + xy * ey + xz * ez), -(yx * ex + yy * ey + yz * ez), -(zx * ex + zy * ey + zz * ez), 1 } };
            return m;
        }
        Mat Persp(float fovY, float aspect, float zn, float zf)
        {
            const float h = 1.0f / tanf(fovY * 0.5f), w = h / aspect;
            Mat m = { { w, 0, 0, 0, 0, h, 0, 0, 0, 0, zf / (zf - zn), 1, 0, 0, -zn * zf / (zf - zn), 0 } };
            return m;
        }

        template <class T> void Rel(T*& p) { if (p) { p->Release(); p = nullptr; } }

        bool SoftwareAdapter(ID3D11Device* dev)
        {
            IDXGIDevice* dxgi = nullptr;
            IDXGIAdapter* adapter = nullptr;
            IDXGIAdapter1* adapter1 = nullptr;
            DXGI_ADAPTER_DESC1 desc{};
            const bool found = SUCCEEDED(dev->QueryInterface(IID_PPV_ARGS(&dxgi))) &&
                               SUCCEEDED(dxgi->GetAdapter(&adapter)) &&
                               SUCCEEDED(adapter->QueryInterface(IID_PPV_ARGS(&adapter1))) &&
                               SUCCEEDED(adapter1->GetDesc1(&desc));
            Rel(adapter1); Rel(adapter); Rel(dxgi);
            // Windows can expose WARP as the primary display adapter without the software flag.
            return found && ((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) ||
                             (desc.VendorId == 0x1414 && desc.DeviceId == 0x008c) ||
                             std::wcscmp(desc.Description, L"Microsoft Basic Display Adapter") == 0 ||
                             std::wcscmp(desc.Description, L"Microsoft Basic Render Driver") == 0);
        }

        bool FrameRun(const Options& o, int run, Acc& acc, Snapshot& snapshot, std::string& note, int& load)
        {
            ID3D11Device* dev = nullptr; ID3D11DeviceContext* ctx = nullptr;
            D3D_FEATURE_LEVEL fl;
            const D3D_FEATURE_LEVEL want[] = { D3D_FEATURE_LEVEL_11_0 };
            const HRESULT hardware = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, want, 1, D3D11_SDK_VERSION, &dev, &fl, &ctx);
            const bool software = FAILED(hardware) || SoftwareAdapter(dev);
            if (software)
            {
                Rel(ctx); Rel(dev);
                // Request the render-only WARP device for this off-screen workload.
                if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, want, 1, D3D11_SDK_VERSION, &dev, &fl, &ctx)))
                { note = "Direct3D 11 is not available"; return false; }
            }
            const UINT side = software ? 20 : 320;
            const std::string sideText = std::to_string(side);
            const D3D_SHADER_MACRO defines[] = { { "XO_GRID_SIDE", sideText.c_str() }, { nullptr, nullptr } };
            ID3DBlob *vsb = nullptr, *psb = nullptr, *err = nullptr;
            bool ok = SUCCEEDED(D3DCompile(kShader, strlen(kShader), "xo", defines, nullptr, "vs", "vs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &vsb, &err)) &&
                      SUCCEEDED(D3DCompile(kShader, strlen(kShader), "xo", defines, nullptr, "ps", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &psb, &err));
            if (!ok) { note = "shader compile failed"; Rel(err); Rel(vsb); Rel(psb); Rel(ctx); Rel(dev); return false; }
            ID3D11VertexShader* vsh = nullptr; ID3D11PixelShader* psh = nullptr;
            dev->CreateVertexShader(vsb->GetBufferPointer(), vsb->GetBufferSize(), nullptr, &vsh);
            dev->CreatePixelShader(psb->GetBufferPointer(), psb->GetBufferSize(), nullptr, &psh);
            Rel(vsb); Rel(psb); Rel(err);

            // WARP renders on the CPU. Keep its workload fixed and separately identified from the GPU scene.
            const UINT W = software ? 320 : 1600, H = software ? 180 : 900;
            D3D11_TEXTURE2D_DESC td{};
            td.Width = W; td.Height = H; td.MipLevels = 1; td.ArraySize = 1; td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_DEFAULT;
            td.Format = DXGI_FORMAT_R8G8B8A8_UNORM; td.BindFlags = D3D11_BIND_RENDER_TARGET;
            ID3D11Texture2D* rt = nullptr; ID3D11RenderTargetView* rtv = nullptr;
            dev->CreateTexture2D(&td, nullptr, &rt);
            dev->CreateRenderTargetView(rt, nullptr, &rtv);
            td.Format = DXGI_FORMAT_D32_FLOAT; td.BindFlags = D3D11_BIND_DEPTH_STENCIL;
            ID3D11Texture2D* ds = nullptr; ID3D11DepthStencilView* dsv = nullptr;
            dev->CreateTexture2D(&td, nullptr, &ds);
            dev->CreateDepthStencilView(ds, nullptr, &dsv);
            D3D11_BUFFER_DESC bd{};
            bd.ByteWidth = 80; bd.Usage = D3D11_USAGE_DYNAMIC; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER; bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            ID3D11Buffer* cb = nullptr;
            dev->CreateBuffer(&bd, nullptr, &cb);
            // Like a game: up to 3 frames in flight, frame time = interval between completed frames.
            D3D11_QUERY_DESC qd{ D3D11_QUERY_EVENT, 0 };
            ID3D11Query* qs[3] = {};
            for (auto& qq : qs) dev->CreateQuery(&qd, &qq);
            if (!vsh || !psh || !rtv || !dsv || !cb || !qs[0] || !qs[1] || !qs[2])
            {
                note = "could not create GPU resources";
                for (auto& qq : qs) Rel(qq);
                Rel(cb); Rel(dsv); Rel(ds); Rel(rtv); Rel(rt); Rel(vsh); Rel(psh); Rel(ctx); Rel(dev);
                return false;
            }
            // Games run with 1 ms timer resolution; without it, driver waits snap to the 15.6 ms default tick and
            // the result depends on whatever other program happened to raise the resolution.
            timeBeginPeriod(1);
            uint64_t frameNo = 0;

            // CPU side "game update": particles integrated every frame (~2-4 ms of work on one core)
            std::vector<float> px(software ? 1600 : 120000), pv(px.size());
            for (size_t i = 0; i < px.size(); i++) { px[i] = (float)(i % 997); pv[i] = (float)((i * 7919) % 101) * 0.01f; }
            volatile float sink = 0;

            const Mat proj = Persp(1.0f, (float)W / (float)H, 0.5f, 500.0f);
            D3D11_VIEWPORT vp{ 0, 0, (float)W, (float)H, 0, 1 };
            LARGE_INTEGER f, t0, prev, now;
            QueryPerformanceFrequency(&f);
            QueryPerformanceCounter(&t0);
            prev = t0;
            // WARP can compile its native shaders on the first draw. Wait for that draw before starting the clock.
            bool priming = software;
            if (priming && o.progress) o.progress(-1.0f, "Preparing the software renderer", 0);
            // Calibration: during warm-up, scale the per-pixel work so a frame takes ~6 ms on this GPU
            // (a typical game's 160 fps). Fixed thereafter; "after" reuses the "before" level.
            const int minLoad = software ? 1 : 4, maxLoad = software ? 256 : 4000;
            int curLoad = load > 0 ? std::clamp(load, minLoad, maxLoad) : software ? 4 : 40;
            const bool calibrate = load <= 0;
            double calStart = 0; int calFrames = 0; int calRounds = 0;
            const double warm = calibrate ? 3.5 : 2.0, measure = std::max(4, o.frameSeconds);
            std::vector<float> ft;
            ft.reserve(20000);
            float shown = 0;
            for (;;)
            {
                QueryPerformanceCounter(&now);
                const double el = priming ? 0.0 : (double)(now.QuadPart - t0.QuadPart) / (double)f.QuadPart;
                if (el > warm + measure || Cancelled(o)) break;
                const float t = (float)el;
                // ~1-3 ms of game-like main-thread work
                float accum = 0;
                for (size_t i = 0; i < px.size(); i++)
                {
                    pv[i] += (px[i] > 500.0f ? -0.02f : 0.02f);
                    px[i] += pv[i];
                    accum += sqrtf(fabsf(px[i])) * sinf(px[i] * 0.001f);
                }
                sink = sink + accum;
                const float radius = software ? 11.0f : 140.0f;
                const Mat view = LookAt(sinf(t * 0.2f) * radius, software ? 8.0f : 60.0f, cosf(t * 0.2f) * radius, 0, 0, 0);
                const Mat vpm = Mul(view, proj);
                D3D11_MAPPED_SUBRESOURCE map{};
                if (SUCCEEDED(ctx->Map(cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &map)))
                {
                    float* d = (float*)map.pData;
                    // HLSL expects column-major by default: write the transpose of our row-major matrix
                    for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) d[c * 4 + r] = vpm.m[r * 4 + c];
                    d[16] = t;
                    d[17] = (float)curLoad;
                    ctx->Unmap(cb, 0);
                }
                const float clear[4] = { 0.04f, 0.05f, 0.06f, 1 };
                ctx->ClearRenderTargetView(rtv, clear);
                ctx->ClearDepthStencilView(dsv, D3D11_CLEAR_DEPTH, 1.0f, 0);
                ctx->OMSetRenderTargets(1, &rtv, dsv);
                ctx->RSSetViewports(1, &vp);
                ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
                ctx->IASetInputLayout(nullptr);
                ctx->VSSetShader(vsh, nullptr, 0);
                ctx->PSSetShader(psh, nullptr, 0);
                ctx->VSSetConstantBuffers(0, 1, &cb);
                ctx->PSSetConstantBuffers(0, 1, &cb);
                ctx->DrawInstanced(36, side * side, 0, 0);
                ctx->End(qs[frameNo % 3]);
                ctx->Flush();
                if (priming || frameNo >= 2)
                {
                    ID3D11Query* wait = priming ? qs[0] : qs[(frameNo - 2) % 3];
                    const ULONGLONG deadline = GetTickCount64() + (priming ? 60000 : 3000);
                    HRESULT status;
                    while ((status = ctx->GetData(wait, nullptr, 0, D3D11_ASYNC_GETDATA_DONOTFLUSH)) == S_FALSE)
                    {
                        if (Cancelled(o) || GetTickCount64() >= deadline) break;
                        if (software) Sleep(1); else YieldProcessor();
                    }
                    if (status != S_OK)
                    {
                        note = Cancelled(o) ? "cancelled" : status == S_FALSE ? "renderer did not finish a frame in time" : "frame rendering failed";
                        break;
                    }
                }
                if (priming)
                {
                    priming = false;
                    QueryPerformanceCounter(&t0);
                    prev = t0;
                    continue;
                }
                frameNo++;
                QueryPerformanceCounter(&now);
                const float ms = (float)((double)(now.QuadPart - prev.QuadPart) * 1000.0 / (double)f.QuadPart);
                prev = now;
                if (calibrate && el < warm - 0.5 && calRounds < 6)
                {
                    if (calFrames == 0) calStart = el;
                    calFrames++;
                    if (el - calStart >= 0.45 && calFrames >= 8)
                    {
                        const double avg = (el - calStart) * 1000.0 / calFrames;
                        const double scale = std::clamp(6.0 / std::max(avg, 0.05), 0.25, 8.0);
                        curLoad = std::clamp((int)(curLoad * scale), minLoad, maxLoad);
                        calFrames = 0; calRounds++;
                    }
                }
                if (el >= warm)
                {
                    ft.push_back(ms);
                    shown = shown * 0.9f + (1000.0f / std::max(ms, 0.01f)) * 0.1f;
                    if (o.progress && (ft.size() % 20) == 0)
                        o.progress(-1.0f, Fmt("FPS stress test (run %d, %.0f s left)%s", run + 1, warm + measure - el, software ? " - software renderer" : ""), shown);
                }
            }
            timeEndPeriod(1);
            for (auto& qq : qs) Rel(qq);
            Rel(cb); Rel(dsv); Rel(ds); Rel(rtv); Rel(rt); Rel(vsh); Rel(psh); Rel(ctx); Rel(dev);
            (void)sink;
            if (Cancelled(o) || !note.empty()) return false;
            if (ft.size() < 30)
            {
                note = Fmt("only %zu of 30 required frames completed", ft.size());
                return false;
            }

            std::vector<float> s = ft;
            std::sort(s.begin(), s.end());
            double total = 0; for (float x : ft) total += x;
            const double mean = total / ft.size();
            auto pct = [&](double p) { size_t i = (size_t)std::min<double>((double)s.size() - 1, p * (double)s.size()); return (double)s[i]; };
            const double median = pct(0.5);
            double var = 0; for (float x : ft) var += (x - mean) * (x - mean);
            int stutters = 0; for (float x : ft) stutters += x > median * 2.0 && x > median + 4.0;
            {
                const size_t h = ft.size() / 2;
                auto stats = [&](size_t b, size_t e, double& avgFps, double& low1) {
                    std::vector<float> part(ft.begin() + b, ft.begin() + e);
                    double sum = 0; for (float x : part) sum += x;
                    avgFps = 1000.0 / (sum / part.size());
                    std::sort(part.begin(), part.end());
                    low1 = 1000.0 / part[std::min(part.size() - 1, (size_t)(0.99 * part.size()))];
                };
                if (h > 50)
                {
                    double a1, l1, a2, l2;
                    stats(0, h, a1, l1);
                    stats(h, ft.size(), a2, l2);
                    acc.Noise("fps_avg", fabs(a1 - a2));
                    acc.Noise("fps_low1", fabs(l1 - l2));
                    acc.Noise("fps_low01", fabs(l1 - l2) * 1.5);
                }
            }
            acc.Add("fps_avg", 1000.0 / mean);
            acc.Add("fps_low1", 1000.0 / pct(0.99));
            acc.Add("fps_low01", 1000.0 / pct(0.999));
            acc.Add("frame_jitter", sqrt(var / ft.size()));
            acc.Add("stutters", stutters * 60.0 / (total / 1000.0));
            if (software) note = "software renderer (reduced workload)";
            snapshot.frameProfile = software ? FrameProfile::Software : FrameProfile::Standard;
            snapshot.frameTimes = std::move(ft);
            load = curLoad;
            return true;
        }
    }

    // ===========================================================================================
    static Snapshot NewSnapshot(const std::string& kind, const Options& o)
    {
        Snapshot s;
        s.kind = kind;
        s.stamp = NowStamp();
        s.os = Sys().Label();
        s.build = Sys().build;
        s.elevated = Sys().elevated;
        s.runs = o.runs;
        s.idleSeconds = o.idleSeconds;
        return s;
    }

    Snapshot Capture(const Options& o, const std::string& kind, const std::string& applied)
    {
        Snapshot s = NewSnapshot(kind, o);
        s.appliedTweaks = applied;
        Acc acc;
        const int runs = std::max(1, o.runs);
        if (o.waitForIdle && !WaitForIdle(o, s.settled)) return s;
        if (!o.waitForIdle) s.settled = true;

        for (int r = 0; r < runs; r++)
        {
            if (o.progress) o.progress((float)r / (float)(runs * (o.frameTest ? 2 : 1)), Fmt("Measuring idle activity (run %d of %d)", r + 1, runs), 0);
            if (!IdleRun(o, r, acc)) return s;
        }
        // one-off values
        const int tasks = EnabledTasks();
        if (tasks >= 0) acc.Add("tasks_enabled", tasks); else acc.Note("tasks_enabled", "task list unavailable");
        acc.Add("startup_items", StartupItems());
        ULARGE_INTEGER freeB{};
        wchar_t sysDrive[8] = L"C:\\";
        GetEnvironmentVariableW(L"SystemDrive", sysDrive, 4);
        std::wstring root = std::wstring(sysDrive) + L"\\";
        if (GetDiskFreeSpaceExW(root.c_str(), &freeB, nullptr, nullptr)) acc.Add("c_free_gb", (double)freeB.QuadPart / (1024.0 * 1024.0 * 1024.0));
        acc.Add("hiberfil_gb", FileGB((root + L"hiberfil.sys").c_str()));
        acc.Add("pagefile_gb", FileGB((root + L"pagefile.sys").c_str()) + FileGB((root + L"swapfile.sys").c_str()));
        double boot = 0; std::string bootNote;
        if (LastBootSeconds(boot, bootNote)) acc.Add("boot_s", boot); else acc.Note("boot_s", bootNote);

        if (o.frameTest)
        {
            int load = o.gpuLoad;
            for (int r = 0; r < runs; r++)
            {
                if (o.progress) o.progress((float)(runs + r) / (float)(runs * 2), Fmt("FPS stress test (run %d of %d)", r + 1, runs), 0);
                std::string note;
                if (!FrameRun(o, r, acc, s, note, load))
                {
                    if (Cancelled(o)) return s;
                    for (const char* id : { "fps_avg", "fps_low1", "fps_low01", "frame_jitter", "stutters" }) acc.Note(id, note);
                    break;
                }
                if (!note.empty()) for (const char* id : { "fps_avg", "fps_low1", "fps_low01" }) acc.Note(id, note);
            }
            s.gpuLoad = load;
        }
        else for (const char* id : { "fps_avg", "fps_low1", "fps_low01", "frame_jitter", "stutters" }) acc.Note(id, "frame test skipped");
        acc.To(s);
        if (o.progress) o.progress(1.0f, "Done", 0);
        return s;
    }

    Snapshot FrameTest(const Options& o)
    {
        Snapshot s = NewSnapshot("fps", o);
        s.settled = true;
        Acc acc;
        const int runs = std::max(1, o.runs);
        int load = o.gpuLoad;
        for (int r = 0; r < runs; r++)
        {
            std::string note;
            if (!FrameRun(o, r, acc, s, note, load))
            {
                for (const char* id : { "fps_avg", "fps_low1", "fps_low01", "frame_jitter", "stutters" }) acc.Note(id, note.empty() ? "cancelled" : note);
                break;
            }
            if (!note.empty()) for (const char* id : { "fps_avg", "fps_low1", "fps_low01" }) acc.Note(id, note);
            if (o.progress) o.progress((float)(r + 1) / (float)runs, "FPS stress test", 0);
        }
        s.gpuLoad = load;
        acc.To(s);
        s.metrics.erase(std::remove_if(s.metrics.begin(), s.metrics.end(), [](const Metric& m) {
                            const MetricDef* d = Def(m.id); return !d || std::string(d->group) != "Frame rate"; }), s.metrics.end());
        return s;
    }

    // ===========================================================================================
    // Storage (tab-separated text, easy to read in a text editor)
    // ===========================================================================================
    static std::wstring g_dir;
    void SetDir(const std::wstring& d) { g_dir = d; }
    std::wstring Dir() { std::wstring d = g_dir.empty() ? AppDataDir() + L"\\Bench" : g_dir; EnsureDir(d); return d; }
    std::wstring PathFor(const std::string& kind) { return Dir() + L"\\" + W(kind) + L".xob"; }

    bool Save(const Snapshot& s, const std::wstring& file)
    {
        auto clean = [](std::string v) { for (char& c : v) if (c == '\t' || c == '\n' || c == '\r') c = ' '; return v; };
        std::string t = "XOB\t1\n";
        t += "kind\t" + clean(s.kind) + "\nstamp\t" + clean(s.stamp) + "\nos\t" + clean(s.os) + Fmt("\nbuild\t%u\nelevated\t%d\nruns\t%d\nidle\t%d\nsettled\t%d\n",
                 s.build, s.elevated ? 1 : 0, s.runs, s.idleSeconds, s.settled ? 1 : 0);
        t += "applied\t" + clean(s.appliedTweaks) + "\n";
        t += Fmt("load\t%d\n", s.gpuLoad);
        if (s.frameProfile == FrameProfile::Software) t += "frame_profile\tsoftware\n";
        if (s.frameProfile == FrameProfile::LegacySoftware) t += "frame_profile\tlegacy-software\n";
        for (const Metric& m : s.metrics)
            t += Fmt("M\t%s\t%d\t%.6g\t%.6g\t", m.id.c_str(), m.available ? 1 : 0, m.value, m.spread) + clean(m.note) + "\n";
        if (!s.frameTimes.empty())
        {
            t += "F";
            const size_t step = std::max<size_t>(1, s.frameTimes.size() / 2000);   // keep files small
            for (size_t i = 0; i < s.frameTimes.size(); i += step) t += Fmt("\t%.3f", s.frameTimes[i]);
            t += "\n";
        }
        // also archive a copy with the timestamp
        WriteFileText(Dir() + L"\\" + W(s.kind) + L"-" + W(NowFileStamp()) + L".xob", t);
        return WriteFileText(file, t);
    }

    bool Load(const std::wstring& file, Snapshot& s)
    {
        std::vector<uint8_t> b;
        if (!ReadFileBytes(file, b)) return false;
        std::string text(b.begin(), b.end());
        s = Snapshot{};
        bool magic = false;
        for (std::string line : Split(text, '\n'))
        {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            auto f = Split(line, '\t');
            if (f.empty()) continue;
            const std::string& k = f[0];
            auto v = [&](size_t i) { return i < f.size() ? f[i] : std::string(); };
            if (k == "XOB") magic = true;
            else if (k == "kind") s.kind = v(1);
            else if (k == "stamp") s.stamp = v(1);
            else if (k == "os") s.os = v(1);
            else if (k == "build") s.build = (uint32_t)atoi(v(1).c_str());
            else if (k == "elevated") s.elevated = v(1) == "1";
            else if (k == "runs") s.runs = atoi(v(1).c_str());
            else if (k == "idle") s.idleSeconds = atoi(v(1).c_str());
            else if (k == "settled") s.settled = v(1) == "1";
            else if (k == "applied") s.appliedTweaks = v(1);
            else if (k == "load") s.gpuLoad = atoi(v(1).c_str());
            else if (k == "frame_profile" && v(1) == "software") s.frameProfile = FrameProfile::Software;
            else if (k == "frame_profile" && v(1) == "legacy-software") s.frameProfile = FrameProfile::LegacySoftware;
            else if (k == "M" && f.size() >= 5)
            {
                Metric m;
                m.id = f[1]; m.available = f[2] == "1"; m.value = atof(f[3].c_str()); m.spread = atof(f[4].c_str()); m.note = v(5);
                s.metrics.push_back(m);
            }
            else if (k == "F") for (size_t i = 1; i < f.size(); i++) s.frameTimes.push_back((float)atof(f[i].c_str()));
        }
        const Metric* fps = s.Find("fps_avg");
        if (s.frameProfile == FrameProfile::Standard && fps && fps->note == "software renderer (no GPU driver)")
            s.frameProfile = FrameProfile::LegacySoftware;
        return magic;
    }

    static std::string J(const std::string& s)
    {
        std::string o = "\"";
        for (unsigned char c : s)
        {
            if (c == '"' || c == '\\') { o += '\\'; o += (char)c; }
            else if (c < 0x20) o += Fmt("\\u%04x", c);
            else o += (char)c;
        }
        return o + "\"";
    }

    std::string ToJson(const Snapshot& s)
    {
        std::string j = "{\"kind\": " + J(s.kind) + ", \"stamp\": " + J(s.stamp) + ", \"os\": " + J(s.os) +
                        Fmt(", \"build\": %u, \"elevated\": %s, \"runs\": %d, \"idle_seconds\": %d, \"settled\": %s, ",
                            s.build, s.elevated ? "true" : "false", s.runs, s.idleSeconds, s.settled ? "true" : "false") +
                        "\"applied\": " + J(s.appliedTweaks) + ", \"metrics\": {";
        bool first = true;
        for (const Metric& m : s.metrics)
        {
            j += std::string(first ? "" : ", ") + J(m.id) + ": " + (m.available ? Fmt("{\"value\": %.6g, \"spread\": %.6g}", m.value, m.spread) : "null");
            first = false;
        }
        return j + "}}";
    }

    // ===========================================================================================
    std::vector<DiffRow> Diff(const Snapshot& a, const Snapshot& b)
    {
        std::vector<DiffRow> rows;
        for (const MetricDef& d : Defs())
        {
            DiffRow r;
            r.def = &d;
            r.before = a.Find(d.id);
            r.after = b.Find(d.id);
            if (!r.before || !r.after || !r.before->available || !r.after->available)
            {
                if (r.before || r.after) rows.push_back(r);
                continue;
            }
            if (std::string_view(d.group) == "Frame rate" &&
                (a.frameProfile != b.frameProfile || a.gpuLoad != b.gpuLoad))
            {
                rows.push_back(r);
                continue;
            }
            r.delta = r.after->value - r.before->value;
            r.pct = fabs(r.before->value) > 1e-9 ? r.delta * 100.0 / fabs(r.before->value) : 0;
            // A change only counts when it is bigger than the noise of both measurements and the per-metric minimums.
            const double threshold = std::max({ d.minDelta, d.minPct / 100.0 * fabs(r.before->value), r.before->spread, r.after->spread });
            if (fabs(r.delta) <= threshold) r.v = Verdict::Same;
            else r.v = ((r.delta < 0) == d.lowerIsBetter) ? Verdict::Better : Verdict::Worse;
            rows.push_back(r);
        }
        return rows;
    }

    std::string DiffJson(const Snapshot& a, const Snapshot& b)
    {
        std::string j = "{\"before\": " + ToJson(a) + ",\n \"after\": " + ToJson(b) + ",\n \"diff\": [\n";
        auto rows = Diff(a, b);
        for (size_t i = 0; i < rows.size(); i++)
        {
            const DiffRow& r = rows[i];
            static const char* names[] = { "better", "worse", "no-measurable-change", "unavailable" };
            j += Fmt("  {\"id\": \"%s\", \"verdict\": \"%s\"", r.def->id, names[(int)r.v]);
            if (r.v != Verdict::Unavailable) j += Fmt(", \"before\": %.6g, \"after\": %.6g, \"delta\": %.6g, \"pct\": %.3g", r.before->value, r.after->value, r.delta, r.pct);
            j += i + 1 < rows.size() ? "},\n" : "}\n";
        }
        return j + "]}\n";
    }
}
