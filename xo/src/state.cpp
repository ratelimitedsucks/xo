#include "state.h"
#include "sandbox.h"
#include "sysinfo.h"
#include "util.h"
#include <windows.h>
#include <algorithm>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

namespace xo
{
    App g_app;
    UiState g_ui;

    static const wchar_t* kDemoKey = L"Software\\XO-Demo";

    // ===========================================================================================
    // Worker thread
    // ===========================================================================================
    struct Request
    {
        JobKind kind = JobKind::None;
        std::vector<std::pair<int, int>> items;     // row, +1 apply / -1 revert
        ApplyOptions opt;
        std::wstring file;
        bool after = false;
        std::string applied;
        bool install = true, tweaks = true;
        look::Appearance appearance;
        bool comps[(int)look::Comp::Count] = { true, true, true };
    };

    struct Event
    {
        enum Type { LogE, StateE, ProgressE, ScanDoneE, SummaryE, DoneE, BenchE, BenchLiveE, LookLiveE, LookDoneE, AppearanceE } type = LogE;
        look::Result appearanceResult;
        look::Appearance appearance;
        int idx = -1;
        State st = State::Unknown;
        std::vector<Probe> probes;
        LogLevel lv = LogLevel::Info;
        std::string text;
        int done = 0, total = 0;
        std::vector<State> states;
        std::vector<std::vector<Probe>> allProbes;
        ApplySummary sum;
        bench::Snapshot snap;
        bool after = false;
        float live = 0, progress = 0;
        std::vector<std::pair<std::string, std::string>> perTool;
    };

    struct App::Worker
    {
        std::thread th;
        std::mutex m;
        std::condition_variable cv;
        std::deque<Request> q;
        std::vector<Event> events;
        int benchMode = 1;
        int gpuLoad = 0;
        std::atomic<bool> cancel{ false };
        std::atomic<bool> quit{ false };
        HWND notify = nullptr;
        bool demo = false;
        const std::vector<Tweak>* cat = nullptr;
        std::wstring journalDir;

        void Post(Event&& e)
        {
            {
                std::lock_guard<std::mutex> l(m);
                events.push_back(std::move(e));
            }
            if (notify) PostMessageW(notify, WM_APP + 1, 0, 0);
        }
        void LogMsg(LogLevel lv, const std::string& s) { Event e; e.type = Event::LogE; e.lv = lv; e.text = s; Post(std::move(e)); }
        void Progress(int done, int total, const std::string& s) { Event e; e.type = Event::ProgressE; e.done = done; e.total = total; e.text = s; Post(std::move(e)); }

        void Main()
        {
            EngineOptions opt;
            if (demo) { opt.sandbox = true; opt.sandboxKey = kDemoKey; opt.build = 26200; }
            Engine e(opt);
            e.Init();
            e.cancel = &cancel;
            if (demo)
            {
                HKEY k = nullptr;
                const bool fresh = RegOpenKeyExW(HKEY_CURRENT_USER, kDemoKey, 0, KEY_READ, &k) != ERROR_SUCCESS;
                if (k) RegCloseKey(k);
                if (fresh) SeedSandbox(e, *cat, 20261124, 0.38f, 0.10f);
            }
            while (!quit)
            {
                Request r;
                {
                    std::unique_lock<std::mutex> l(m);
                    cv.wait(l, [&] { return quit || !q.empty(); });
                    if (quit) break;
                    r = std::move(q.front());
                    q.pop_front();
                }
                cancel = false;
                switch (r.kind)
                {
                case JobKind::Scan: Scan(e); break;
                case JobKind::Apply: Apply(e, r); break;
                case JobKind::Undo: Undo(e, r); break;
                case JobKind::Bench:
                case JobKind::Fps:
                    Bench(r);
                    break;
                case JobKind::Look:
                    Look(e, r);
                    break;
                case JobKind::Appearance:
                {
                    auto result = look::ApplyAppearance(r.appearance, e, journalDir);
                    for (const auto& item : result.perTool)
                        LogMsg(item.second == "applied" ? LogLevel::Ok : LogLevel::Warn, item.first + ": " + item.second);
                    Event ev; ev.type = Event::AppearanceE; ev.appearanceResult = std::move(result);
                    ev.appearance = look::ReadAppearance(e);
                    for (const auto& item : ev.appearanceResult.perTool)
                        if (item.first == "Wallpaper" && item.second == "applied") ev.appearance.wallpaper = true;
                    Post(std::move(ev));
                    break;
                }
                case JobKind::Explorer:
                {
                    std::string err;
                    Progress(0, 1, "Restarting Explorer");
                    if (e.RestartExplorer(err)) LogMsg(LogLevel::Ok, "Explorer restarted");
                    else LogMsg(LogLevel::Error, "Explorer restart failed: " + err);
                    break;
                }
                default: break;
                }
                Event d; d.type = Event::DoneE; Post(std::move(d));
            }
        }

        void Scan(Engine& e)
        {
            Progress(0, (int)cat->size(), "Reading installed apps");
            e.RefreshPackages();
            Event ev; ev.type = Event::ScanDoneE;
            ev.appearance = look::ReadAppearance(e);
            ev.states.resize(cat->size());
            ev.allProbes.resize(cat->size());
            for (size_t i = 0; i < cat->size(); i++)
            {
                if ((i & 7) == 0) Progress((int)i, (int)cat->size(), (*cat)[i].name);
                ev.states[i] = e.Detect((*cat)[i], &ev.allProbes[i]);
            }
            if (!e.PackagesKnown()) LogMsg(LogLevel::Warn, "Could not list installed apps; app removal states are unknown");
            Post(std::move(ev));
        }

        void Apply(Engine& e, const Request& r)
        {
            ApplySummary s;
            Journal j;
            int nApply = 0, nRevert = 0;
            for (auto& it : r.items) (it.second > 0 ? nApply : nRevert)++;
            std::string title;
            if (nApply) title = Fmt("%d applied", nApply);
            if (nRevert) title += (title.empty() ? "" : ", ") + Fmt("%d reverted", nRevert);
            if (!j.Open(journalDir, title))
            {
                LogMsg(LogLevel::Error, "Could not create the undo journal in " + U(journalDir) + "; nothing was changed");
                s.valid = true; s.cancelled = true;
                s.failures.push_back({ "Undo journal", "could not be created in " + U(journalDir) });
                s.failed = (int)r.items.size();
                Event ev; ev.type = Event::SummaryE; ev.sum = s;
                Post(std::move(ev));
                return;
            }
            s.journal = j.File();
            LogMsg(LogLevel::Info, Fmt("Session started: %d to apply, %d to revert", nApply, nRevert));
            e.applyForce = r.opt.force;

            bool needAdmin = false;
            for (auto& it : r.items)
            {
                const Tweak& t = (*cat)[it.first];
                if (demo || SupportsBuild(t, e.Options().build)) needAdmin |= Engine::NeedsAdmin(t);
            }
            if (r.opt.restorePoint && needAdmin && demo) LogMsg(LogLevel::Info, "Sandbox demo: no restore point needed");
            else if (r.opt.restorePoint && needAdmin)
            {
                s.restorePoint = true;
                Progress(0, (int)r.items.size(), "Creating a restore point");
                std::string err;
                s.restorePointOk = e.CreateRestorePoint("XO - before changes", err);
                if (s.restorePointOk) LogMsg(LogLevel::Ok, "Restore point created");
                else { s.restorePointError = err; LogMsg(LogLevel::Warn, "Restore point not created: " + err); }
            }

            int n = 0;
            bool appxChanged = false;
            auto logfn = [&](const std::string& line) { LogMsg(LogLevel::Info, line); };
            for (auto& it : r.items)
            {
                if (cancel) { s.cancelled = true; LogMsg(LogLevel::Warn, "Cancelled"); break; }
                const Tweak& t = (*cat)[it.first];
                if (!demo && !SupportsBuild(t, e.Options().build))
                {
                    LogMsg(LogLevel::Warn, "Skipped " + t.name + " (not for this Windows build)");
                    s.skipped++; n++;
                    continue;
                }
                const bool apply = it.second > 0;
                Progress(n, (int)r.items.size(), t.name);
                LogMsg(LogLevel::Step, std::string(apply ? "Apply  " : "Revert ") + t.name);
                j.BeginTweak(t.id, apply);
                std::vector<Action> acts = apply ? t.apply : Engine::RevertActions(t);
                const bool appx = std::any_of(acts.begin(), acts.end(), [](const Action& a) { return a.op == Op::AppxRemove; });
                if (appx && !appxChanged) e.RefreshPackages();
                bool ok = true;
                bool hardFail = false;       // a real failure, as opposed to a change Windows itself refused
                std::string firstErr, firstBlock;
                for (const Action& a : acts)
                {
                    if (cancel) { ok = false; hardFail = true; firstErr = "cancelled"; break; }
                    std::string err;
                    if (!e.Run(a, &j, err, logfn))
                    {
                        ok = false;
                        const bool blocked = e.LastActionBlockedByOS();
                        if (blocked) { if (firstBlock.empty()) firstBlock = err; }
                        else { hardFail = true; if (firstErr.empty()) firstErr = err; }
                        LogMsg(blocked ? LogLevel::Warn : LogLevel::Error, "  " + Engine::Describe(a) + " - " + err);
                    }
                }
                if (demo) SimulateCommandEffects(e, t, apply);
                if (appx) { e.RefreshPackages(); appxChanged = true; }
                Event st; st.type = Event::StateE; st.idx = it.first;
                st.st = e.Detect(t, &st.probes);
                st.text = ok ? std::string() : (hardFail ? firstErr : firstBlock);
                Post(std::move(st));
                if (ok)
                {
                    (apply ? s.applied : s.reverted)++;
                    s.needReboot |= (t.flags & F_REBOOT) != 0;
                    s.needExplorer |= (t.flags & F_EXPLORER) != 0;
                    s.needSignout |= (t.flags & F_SIGNOUT) != 0;
                    LogMsg(LogLevel::Ok, std::string("  done"));
                }
                else if (!hardFail)
                {
                    // Every failing step was refused by Windows itself, not by XO. Report it as blocked,
                    // not failed, so a protected-by-design item (Defender under Tamper Protection, a
                    // protected task) doesn't read as something the user broke.
                    s.blocked++;
                    s.blockedByWindows.push_back({ t.name, firstBlock });
                    LogMsg(LogLevel::Warn, "  blocked by Windows (nothing XO can change here)");
                }
                else
                {
                    s.failed++;
                    s.failures.push_back({ t.name, firstErr });
                }
                n++;
            }
            j.Close();
            e.applyForce = false;
            if (appxChanged) Scan(e);  // refresh individual picks and grouped app rows together
            e.BroadcastSettingsChange();
            if (r.opt.restartExplorer && s.needExplorer && !s.cancelled && !demo)
            {
                Progress(n, (int)r.items.size(), "Restarting Explorer");
                std::string err;
                if (e.RestartExplorer(err)) { s.needExplorer = false; LogMsg(LogLevel::Ok, "Explorer restarted"); }
                else LogMsg(LogLevel::Warn, "Explorer restart failed: " + err);
            }
            {
                std::string fin = Fmt("Finished: %d applied", s.applied);
                if (s.reverted) fin += Fmt(", %d reverted", s.reverted);
                if (s.blocked)  fin += Fmt(", %d blocked by Windows", s.blocked);
                if (s.failed)   fin += Fmt(", %d failed", s.failed);
                LogMsg(s.failed ? LogLevel::Warn : LogLevel::Ok, fin);
            }
            s.valid = true;
            Event ev; ev.type = Event::SummaryE; ev.sum = s;
            Post(std::move(ev));
        }

        bench::Options BenchOptions()
        {
            bench::Options o;
            if (benchMode == 0) { o.idleSeconds = 15; o.runs = 1; o.frameSeconds = 8; }
            else if (benchMode == 2) { o.idleSeconds = 45; o.runs = 3; o.frameSeconds = 15; }
            else { o.idleSeconds = 30; o.runs = 2; o.frameSeconds = 12; }
            if (demo) { o.idleSeconds = 4; o.runs = 1; o.frameSeconds = 4; o.waitForIdle = false; }
            o.cancel = &cancel;
            o.gpuLoad = gpuLoad;
            o.progress = [this](float p, const std::string& phase, float live) {
                Event ev; ev.type = Event::BenchLiveE; ev.progress = p; ev.text = phase; ev.live = live;
                Post(std::move(ev));
            };
            return o;
        }

        void Bench(const Request& r)
        {
            const bench::Options o = BenchOptions();
            bench::Snapshot s;
            if (r.kind == JobKind::Fps)
            {
                LogMsg(LogLevel::Step, "FPS stress test");
                s = bench::FrameTest(o);
                if (!cancel) bench::Save(s, bench::PathFor("fps"));
            }
            else
            {
                LogMsg(LogLevel::Step, r.after ? "Test after: measuring" : "Test before: measuring");
                s = bench::Capture(o, r.after ? "after" : "before", r.applied);
                if (!cancel) bench::Save(s, bench::PathFor(r.after ? "after" : "before"));
            }
            if (cancel) { LogMsg(LogLevel::Warn, "Benchmark cancelled"); return; }
            LogMsg(LogLevel::Ok, std::string("Benchmark saved") + (s.settled ? "" : " (Windows never fully settled; numbers are noisier)"));
            Event ev; ev.type = Event::BenchE; ev.snap = s; ev.after = r.after; ev.text = r.kind == JobKind::Fps ? "fps" : (r.after ? "after" : "before");
            Post(std::move(ev));
        }

        void Look(Engine& e, const Request& r)
        {
            auto live = [this](float p, const std::string& s) { Event ev; ev.type = Event::LookLiveE; ev.progress = p; ev.text = s; Post(std::move(ev)); };
            std::vector<std::pair<std::string, std::string>> results;
            bool lookTweaksOk = true, restartExplorer = false;
            if (r.install && r.tweaks)
            {
                // Apply the native appearance changes with the same undo journal as other tweaks.
                Journal j;
                if (j.Open(journalDir, "X-Lite look tweaks"))
                {
                    int applied = 0;
                    bool restartWindows = false;
                    for (size_t i = 0; i < cat->size(); i++)
                    {
                        const Tweak& t = (*cat)[i];
                        if (!(t.presets & P_LOOK) || t.tier == Tier::Destructive) continue;
                        const State st = e.Detect(t);
                        if (st == State::Applied || st == State::NotPresent || st == State::NotApplicable) continue;
                        live(0.02f, "Applying " + t.name);
                        j.BeginTweak(t.id, true);
                        bool ok = true;
                        std::string err;
                        for (const Action& a : t.apply) ok &= e.Run(a, &j, err, nullptr);
                        if (demo) SimulateCommandEffects(e, t, true);
                        Event s; s.type = Event::StateE; s.idx = (int)i; s.st = e.Detect(t, &s.probes); s.text = ok ? std::string() : err;
                        Post(std::move(s));
                        applied += ok;
                        lookTweaksOk &= ok;
                        restartExplorer |= (t.flags & F_EXPLORER) != 0;
                        restartWindows |= ok && (t.flags & F_REBOOT) != 0;
                        if (!ok) results.emplace_back(t.name, err);
                    }
                    j.Close();
                    e.BroadcastSettingsChange();
                    results.push_back({ "Look tweaks", Fmt("%d applied", applied) });
                    if (restartWindows) results.emplace_back("Windows", "Restart to finish applying window effects");
                }
                else
                {
                    results.push_back({ "Look tweaks", "undo journal could not be created; skipped" });
                    lookTweaksOk = false;
                }
            }
            look::Options o;
            for (int i = 0; i < (int)look::Comp::Count; i++) o.comps[i] = r.comps[i];
            o.sandbox = demo;
            o.restartExplorer = restartExplorer;
            o.cancel = &cancel;
            o.progress = live;
            o.log = [this](const std::string& s) { LogMsg(LogLevel::Info, s); };
            LogMsg(LogLevel::Step, r.install ? "Setting up the X-Lite look" : "Removing the X-Lite look");
            look::Result res = r.install ? look::Install(o) : look::Remove(o);
            for (auto& t : res.perTool) results.push_back(t);
            for (auto& t : res.perTool)
                LogMsg(t.second == "ok" || t.second == "removed" || t.second == "already set up" ? LogLevel::Ok : LogLevel::Warn, "  " + t.first + ": " + t.second);
            Event ev; ev.type = Event::LookDoneE; ev.perTool = results; ev.after = res.ok && lookTweaksOk; ev.text = r.install ? "install" : "remove";
            Post(std::move(ev));
        }

        void Undo(Engine& e, const Request& r)
        {
            Progress(0, 1, "Undoing changes");
            LogMsg(LogLevel::Step, "Undo session " + U(r.file));
            int ok = 0, failed = 0, skipped = 0;
            Journal::Undo(r.file, e, [&](const std::string& l) { LogMsg(LogLevel::Info, l); }, ok, failed, skipped);
            e.BroadcastSettingsChange();
            LogMsg(failed ? LogLevel::Warn : LogLevel::Ok, Fmt("Undo finished: %d restored, %d failed, %d not undoable", ok, failed, skipped));
            ApplySummary s;
            s.valid = true; s.wasUndo = true;
            s.applied = ok; s.failed = failed; s.skipped = skipped;
            s.needExplorer = true;
            Event ev; ev.type = Event::SummaryE; ev.sum = s;
            Post(std::move(ev));
            Scan(e);
        }
    };

    // ===========================================================================================
    void App::Init(bool demoMode, void* notifyHwnd)
    {
        demo = demoMode;
        catalog = BuildCatalog();
        appearanceAssets = look::FindAppearanceAssets();
        rows.resize(catalog.size());
        for (size_t i = 0; i < catalog.size(); i++)
        {
            rows[i].t = &catalog[i];
            rows[i].needsAdmin = Engine::NeedsAdmin(catalog[i]);
            rows[i].oneWay = OneWay(catalog[i]);
        }
        journalDir = demo ? AppDataDir() + L"\\DemoJournal" : Journal::DefaultDir();
        if (demo) bench::SetDir(AppDataDir() + L"\\DemoBench");
        look::SetSandbox(demo);
        for (int i = 0; i < (int)look::Comp::Count; i++)
            lookPick[i] = demo ? ((look::Comp)i == look::Comp::StartAllBack || (look::Comp)i == look::Comp::Everything)
                               : look::DefaultSelected((look::Comp)i);
        RefreshLook();
        LoadBench();
        EnsureDir(journalDir);
        RefreshSessions();

        w_ = new Worker();
        w_->notify = (HWND)notifyHwnd;
        w_->demo = demo;
        w_->cat = &catalog;
        w_->journalDir = journalDir;
        w_->th = std::thread([this] { w_->Main(); });
        Log(LogLevel::Info, std::string("XO started on ") + (demo ? "a sandboxed demo of Windows 11 Pro 25H2" : Sys().Label()) +
                                (demo ? "" : (Sys().elevated ? " (administrator)" : " (read-only: not elevated)")));
        Log(LogLevel::Info, Fmt("%zu tweaks in the catalog", catalog.size()));
        if (!demo && Sys().otherAccount)
            Log(LogLevel::Warn, "XO runs as a different administrator account than the signed-in user: per-user (HKCU) tweaks would change that admin's settings, not yours");
    }

    void App::Shutdown()
    {
        if (!w_) return;
        w_->cancel = true;
        {
            std::lock_guard<std::mutex> l(w_->m);
            w_->quit = true;
        }
        w_->cv.notify_all();
        if (w_->th.joinable()) w_->th.join();
        delete w_;
        w_ = nullptr;
    }

    static void Enqueue(App::Worker* w, Request&& r)
    {
        {
            std::lock_guard<std::mutex> l(w->m);
            w->q.push_back(std::move(r));
        }
        w->cv.notify_all();
    }

    void App::StartScan()
    {
        if (!w_ || Busy()) return;
        job = {}; job.kind = JobKind::Scan; job.current = "Scanning";
        Request r; r.kind = JobKind::Scan;
        Enqueue(w_, std::move(r));
    }

    void App::StartApply(const ApplyOptions& opt)
    {
        if (!w_ || Busy()) return;
        Request r; r.kind = JobKind::Apply; r.opt = opt;
        // Reverts first (they free things up), then applies, both in catalog order.
        for (int pass = 0; pass < 2; pass++)
            for (size_t i = 0; i < rows.size(); i++)
                if (rows[i].pending == (pass == 0 ? -1 : 1)) r.items.push_back({ (int)i, rows[i].pending });
        if (r.items.empty()) return;
        job = {}; job.kind = JobKind::Apply; job.total = (int)r.items.size(); job.current = "Starting";
        summary = {};
        for (auto& it : r.items) { rows[it.first].lastFailed = false; rows[it.first].lastError.clear(); }
        Enqueue(w_, std::move(r));
    }

    void App::StartUndo(const std::wstring& file)
    {
        if (!w_ || Busy()) return;
        job = {}; job.kind = JobKind::Undo; job.total = 1; job.current = "Undoing";
        summary = {};
        Request r; r.kind = JobKind::Undo; r.file = file;
        Enqueue(w_, std::move(r));
    }

    void App::StartRestartExplorer()
    {
        if (!w_ || Busy()) return;
        job = {}; job.kind = JobKind::Explorer; job.total = 1; job.current = "Restarting Explorer";
        Request r; r.kind = JobKind::Explorer;
        Enqueue(w_, std::move(r));
    }

    void App::StartBench(bool after)
    {
        if (!w_ || Busy()) return;
        job = {}; job.kind = JobKind::Bench; job.total = 1; job.current = after ? "Test after" : "Test before";
        benchLive.clear(); benchProgress = 0; benchPhase = job.current;
        w_->benchMode = benchMode;
        w_->gpuLoad = (after && haveBefore) ? benchBefore.gpuLoad : 0;   // same frame-test load as Test before
        Request r; r.kind = JobKind::Bench; r.after = after;
        for (const Row& row : rows) if (row.state == State::Applied) r.applied += (r.applied.empty() ? "" : ",") + row.t->id;
        Enqueue(w_, std::move(r));
    }

    void App::StartFpsTest()
    {
        if (!w_ || Busy()) return;
        job = {}; job.kind = JobKind::Fps; job.total = 1; job.current = "FPS stress test";
        benchLive.clear(); benchProgress = 0; benchPhase = job.current;
        w_->benchMode = benchMode;
        w_->gpuLoad = 0;
        Request r; r.kind = JobKind::Fps;
        Enqueue(w_, std::move(r));
    }

    void App::RefreshLook()
    {
        for (int i = 0; i < (int)look::Comp::Count; i++) lookState[i] = look::Detect((look::Comp)i);
    }

    void App::StartLook(bool install)
    {
        if (!w_ || Busy()) return;
        job = {}; job.kind = JobKind::Look; job.total = 1; job.current = install ? "Setting up the X-Lite look" : "Removing the X-Lite look";
        lookDone = false; lookResult.clear(); lookProgress = 0; lookPhase = job.current;
        Request r; r.kind = JobKind::Look; r.install = install; r.tweaks = lookTweaks && install;
        for (int i = 0; i < (int)look::Comp::Count; i++) r.comps[i] = install ? lookPick[i] : true;
        Enqueue(w_, std::move(r));
    }

    void App::StartAppearance(const look::Appearance& selection)
    {
        if (!w_ || Busy() || (!selection.wallpaper && selection.pointer == look::Pointer::Keep)) return;
        job = {}; job.kind = JobKind::Appearance; job.current = "Applying desktop appearance";
        appearanceResult = {};
        Request r; r.kind = JobKind::Appearance; r.appearance = selection;
        Enqueue(w_, std::move(r));
    }

    void App::LoadBench()
    {
        haveBefore = bench::Load(bench::PathFor("before"), benchBefore);
        haveAfter = haveBefore && bench::Load(bench::PathFor("after"), benchAfter) && benchAfter.stamp > benchBefore.stamp;
        haveFps = bench::Load(bench::PathFor("fps"), benchFps);
    }

    bool App::RestartForTestAfter(std::string& err)
    {
        if (demo) { err = "not in the demo"; return false; }
        HKEY k = nullptr;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce", 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) != ERROR_SUCCESS)
        { err = "cannot register the resume step"; return false; }
        const std::wstring cmd = L"\"" + ExePath() + L"\" --bench-after";
        RegSetValueExW(k, L"XO-TestAfter", 0, REG_SZ, (const BYTE*)cmd.c_str(), (DWORD)((cmd.size() + 1) * sizeof(wchar_t)));
        RegCloseKey(k);
        HANDLE tok = nullptr;
        if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &tok))
        {
            TOKEN_PRIVILEGES tp{};
            tp.PrivilegeCount = 1;
            LookupPrivilegeValueW(nullptr, SE_SHUTDOWN_NAME, &tp.Privileges[0].Luid);
            tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
            AdjustTokenPrivileges(tok, FALSE, &tp, 0, nullptr, nullptr);
            CloseHandle(tok);
        }
        if (!ExitWindowsEx(EWX_REBOOT, SHTDN_REASON_MAJOR_OTHER | SHTDN_REASON_MINOR_OTHER | SHTDN_REASON_FLAG_PLANNED))
        {
            err = "Windows refused to restart";
            return false;
        }
        return true;
    }

    void App::Cancel()
    {
        if (w_ && Busy()) { w_->cancel = true; job.cancelling = true; }
    }

    void App::RefreshSessions()
    {
        sessions = Journal::List(journalDir);
        if (!demo)     // the other place sessions live (elevated sessions in ProgramData, per-user ones in AppData)
            for (const std::wstring& d : Journal::Dirs())
                if (_wcsicmp(d.c_str(), journalDir.c_str()) != 0)
                    for (auto& x : Journal::List(d)) sessions.push_back(x);
        std::sort(sessions.begin(), sessions.end(), Journal::NewestFirst);
    }

    void App::Pump()
    {
        if (!w_) return;
        std::vector<Event> evs;
        {
            std::lock_guard<std::mutex> l(w_->m);
            evs.swap(w_->events);
        }
        for (Event& e : evs)
        {
            switch (e.type)
            {
            case Event::LogE: Log(e.lv, e.text); break;
            case Event::ProgressE: job.done = e.done; job.total = e.total; job.current = e.text; break;
            case Event::StateE:
                if (e.idx >= 0 && e.idx < (int)rows.size())
                {
                    Row& r = rows[e.idx];
                    r.state = e.st;
                    r.probes = std::move(e.probes);
                    r.lastFailed = !e.text.empty();
                    r.lastError = e.text;
                    r.pending = 0;
                }
                break;
            case Event::ScanDoneE:
                scanned = true;
                currentAppearance = e.appearance;
                for (size_t i = 0; i < rows.size() && i < e.states.size(); i++)
                {
                    rows[i].state = e.states[i];
                    rows[i].probes = std::move(e.allProbes[i]);
                    // Drop pending changes that no longer make sense after the rescan.
                    const bool sat = rows[i].state == State::Applied || rows[i].state == State::NotPresent;
                    if ((rows[i].pending > 0 && sat) || (rows[i].pending < 0 && !sat) || !CanToggle(rows[i])) rows[i].pending = 0;
                }
                scanned = true;
                scanStamp = NowStamp();
                Log(LogLevel::Info, Fmt("Scan complete: %d applied, %d not applied, %d partial", CountState(State::Applied) + CountState(State::NotPresent),
                                        CountState(State::NotApplied), CountState(State::Partial)));
                break;
            case Event::SummaryE:
                summary = e.sum;
                RefreshSessions();
                break;
            case Event::DoneE:
                job = {};
                break;
            case Event::BenchLiveE:
                if (e.progress >= 0) benchProgress = e.progress;
                benchPhase = e.text;
                if (e.live > 0 || !benchLive.empty())
                {
                    benchLiveIsFps = e.text.find("FPS") != std::string::npos;
                    benchLive.push_back(e.live);
                    if (benchLive.size() > 240) benchLive.erase(benchLive.begin());
                }
                job.current = e.text;
                break;
            case Event::LookLiveE:
                lookProgress = e.progress;
                lookPhase = e.text;
                job.current = e.text;
                break;
            case Event::AppearanceE:
                appearanceResult = std::move(e.appearanceResult);
                currentAppearance = e.appearance;
                RefreshSessions();
                break;
            case Event::LookDoneE:
                lookDone = true;
                lookOk = e.after;
                lookWasRemove = e.text == "remove";
                lookResult = e.perTool;
                RefreshLook();
                break;
            case Event::BenchE:
                if (e.text == "fps") { benchFps = std::move(e.snap); haveFps = true; }
                else if (e.after) { benchAfter = std::move(e.snap); haveAfter = true; }
                else { benchBefore = std::move(e.snap); haveBefore = true; haveAfter = false; }
                benchProgress = 1;
                break;
            }
        }
    }

    void App::Log(LogLevel lv, const std::string& text)
    {
        SYSTEMTIME t; GetLocalTime(&t);
        log.push_back({ Fmt("%02d:%02d:%02d", t.wHour, t.wMinute, t.wSecond), text, lv });
        if (log.size() > 4000) log.erase(log.begin(), log.begin() + 1000);
    }

    // ---- pending ------------------------------------------------------------------------------
    static bool Satisfied(const Row& r) { return r.state == State::Applied || r.state == State::NotPresent; }

    bool App::SwitchOn(const Row& r) const
    {
        if (r.pending > 0) return true;
        if (r.pending < 0) return false;
        return Satisfied(r);
    }

    bool App::CanToggle(const Row& r) const
    {
        if (!scanned) return false;
        if (r.state == State::NotApplicable || r.state == State::NotPresent) return false;
        if (Satisfied(r) && r.pending == 0 && r.oneWay) return false;
        return true;
    }

    void App::SetPending(int i, int dir)
    {
        if (i < 0 || i >= (int)rows.size() || Busy()) return;
        rows[i].pending = dir;
    }

    void App::Toggle(int i)
    {
        if (i < 0 || i >= (int)rows.size() || Busy()) return;
        Row& r = rows[i];
        if (!CanToggle(r)) return;
        const bool sat = Satisfied(r);
        if (SwitchOn(r)) r.pending = sat ? (r.oneWay ? 0 : -1) : 0;
        else r.pending = sat ? 0 : 1;
    }

    void App::ClearPending() { for (Row& r : rows) r.pending = 0; }
    int  App::PendingCount() const { int n = 0; for (const Row& r : rows) n += r.pending != 0; return n; }
    int  App::PendingApply() const { int n = 0; for (const Row& r : rows) n += r.pending > 0; return n; }
    int  App::PendingRevert() const { int n = 0; for (const Row& r : rows) n += r.pending < 0; return n; }
    bool App::PendingNeedsAdmin() const { for (const Row& r : rows) if (r.pending && r.needsAdmin) return true; return false; }
    bool App::PendingHasDestructive() const
    {
        for (const Row& r : rows) if (r.pending > 0 && r.t->tier == Tier::Destructive) return true;
        return false;
    }

    int App::StagePreset(const PresetInfo& p)
    {
        int n = 0;
        for (Row& r : rows)
        {
            if (!InPreset(*r.t, p) || Satisfied(r) || !CanToggle(r) || r.pending > 0) continue;
            r.pending = 1;
            n++;
        }
        return n;
    }

    std::vector<std::string> App::PendingIds() const
    {
        std::vector<std::string> ids;
        for (const Row& r : rows) if (r.pending) ids.push_back((r.pending < 0 ? "-" : "") + r.t->id);
        return ids;
    }

    void App::StageIds(const std::vector<std::string>& ids, bool apply)
    {
        for (const std::string& raw : ids)
        {
            const bool rev = (!raw.empty() && raw[0] == '-') || !apply;
            const int i = FindRow(!raw.empty() && raw[0] == '-' ? raw.substr(1) : raw);
            if (i < 0) continue;
            Row& r = rows[i];
            if (!CanToggle(r)) continue;
            // Only re-stage what still makes sense after this scan (state may differ from the old instance's).
            const bool sat = Satisfied(r);
            if (rev) { if (sat && !r.oneWay) r.pending = -1; }
            else if (!sat) r.pending = 1;
        }
    }

    // ---- stats --------------------------------------------------------------------------------
    int App::CountIn(Category c, int* applied) const
    {
        int n = 0, a = 0;
        for (const Row& r : rows)
            if (r.t->cat == c && !(r.t->flags & F_APP_PICK) && r.state != State::NotApplicable)
            {
                n++;
                if (Satisfied(r)) a++;
            }
        if (applied) *applied = a;
        return n;
    }

    int App::Score() const
    {
        float have = 0, total = 0;
        for (const Row& r : rows)
        {
            if (r.t->tier == Tier::Destructive || r.state == State::NotApplicable || r.state == State::Unknown) continue;
            const float wgt = r.t->tier == Tier::Recommended ? 3.0f : 1.5f;
            total += wgt;
            if (Satisfied(r)) have += wgt;
            else if (r.state == State::Partial) have += wgt * 0.5f;
        }
        return total > 0 ? (int)(have * 100.0f / total + 0.5f) : 0;
    }

    int App::CountState(State s) const { int n = 0; for (const Row& r : rows) n += r.state == s; return n; }

    int App::FindRow(const std::string& id) const
    {
        for (size_t i = 0; i < rows.size(); i++) if (rows[i].t->id == id) return (int)i;
        return -1;
    }
}
