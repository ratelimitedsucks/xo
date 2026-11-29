// XO — entry point: GUI, headless CLI, off-screen screenshots and the end-to-end UI test.
#include "cli.h"
#include "gfx.h"
#include "sandbox.h"
#include "settings.h"
#include "state.h"
#include "sysinfo.h"
#include "theme.h"
#include "ui.h"
#include "util.h"
#include "views.h"
#include "window.h"

#include <windows.h>
#include <shellapi.h>
#include <algorithm>
#include <functional>

using namespace xo;

namespace
{
    std::vector<std::wstring> Args()
    {
        int argc = 0;
        LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        std::vector<std::wstring> a;
        for (int i = 1; i < argc; i++) a.push_back(argv[i]);
        LocalFree(argv);
        return a;
    }
    bool Has(const std::vector<std::wstring>& a, const wchar_t* f) { for (auto& s : a) if (_wcsicmp(s.c_str(), f) == 0) return true; return false; }
    std::wstring Arg(const std::vector<std::wstring>& a, const wchar_t* f)
    {
        for (size_t i = 0; i + 1 < a.size(); i++) if (_wcsicmp(a[i].c_str(), f) == 0) return a[i + 1];
        return {};
    }

    bool Pump()
    {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            if (msg.message == WM_QUIT) return false;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        return true;
    }

    // ---- off-screen driver (screenshots + UI test) -------------------------------------------------
    struct Driver
    {
        AppWindow& w;
        std::wstring dir;
        int failures = 0;
        std::string report;

        void Frame(int n = 1)
        {
            for (int i = 0; i < n; i++) { Pump(); w.Render(); }
        }
        bool WaitFor(const std::function<bool()>& pred, double seconds)
        {
            const ULONGLONG t0 = GetTickCount64();
            while (GetTickCount64() - t0 < (ULONGLONG)(seconds * 1000))
            {
                Frame();
                if (pred()) return true;
                Sleep(10);
            }
            return pred();
        }
        void Shot(const char* name)
        {
            Frame(6);
            w.captureNext = dir + L"\\" + W(name) + L".png";
            w.Render();
            Log(std::string("shot  ") + name + ".png");
        }
        void Log(const std::string& s) { report += s + "\n"; }
        void Check(bool ok, const std::string& what)
        {
            Log(std::string(ok ? "PASS  " : "FAIL  ") + what);
            if (!ok) failures++;
        }
        void MouseAway() { ImGui::SetCurrentContext(w.ctx); ImGui::GetIO().AddMousePosEvent(-FLT_MAX, -FLT_MAX); Frame(2); }
        bool Click(const std::string& key)
        {
            ImRect r;
            if (!ui::FindMark(key, r)) { Check(false, "control exists: " + key); return false; }
            ImGui::SetCurrentContext(w.ctx);
            ImGuiIO& io = ImGui::GetIO();
            const ImVec2 c((r.Min.x + r.Max.x) * 0.5f, (r.Min.y + r.Max.y) * 0.5f);
            io.AddMousePosEvent(c.x, c.y);
            Frame(2);
            io.AddMouseButtonEvent(0, true);
            Frame(2);
            io.AddMouseButtonEvent(0, false);
            Frame(3);
            return true;
        }
        bool RightClick(const std::string& key)
        {
            ImRect r;
            if (!ui::FindMark(key, r)) { Check(false, "control exists: " + key); return false; }
            ImGui::SetCurrentContext(w.ctx);
            ImGuiIO& io = ImGui::GetIO();
            io.AddMousePosEvent((r.Min.x + r.Max.x) * 0.5f, (r.Min.y + r.Max.y) * 0.5f);
            Frame(2);
            io.AddMouseButtonEvent(1, true);
            Frame(2);
            io.AddMouseButtonEvent(1, false);
            Frame(3);
            return true;
        }
        void Hover(const std::string& key)
        {
            ImRect r;
            if (!ui::FindMark(key, r)) return;
            ImGui::SetCurrentContext(w.ctx);
            ImGui::GetIO().AddMousePosEvent((r.Min.x + r.Max.x) * 0.5f, (r.Min.y + r.Max.y) * 0.5f);
            Frame(3);
        }
    };

    void ResetUi()
    {
        g_ui = UiState{};
        g_ui.scrollTo = 0;
        g_app.ClearPending();
        g_app.summary = {};
    }

    int FirstRow(const std::function<bool(const Row&)>& pred)
    {
        for (size_t i = 0; i < g_app.rows.size(); i++) if (pred(g_app.rows[i])) return (int)i;
        return -1;
    }

    void Scenes(Driver& d, const std::string& only)
    {
        auto want = [&](const char* n) { return only.empty() || only == "all" || only == n; };
        if (want("startup"))
        {
            auto draw = d.w.onDraw;
            d.w.onDraw = [&] { views::DrawStartup(d.w, StartupState::Checking, 1.f, nullptr); };
            d.Shot("00-startup");
            d.w.onDraw = std::move(draw);
        }
        if (want("overview")) { ResetUi(); d.MouseAway(); d.Shot("01-overview"); }
        if (want("debloat")) { ResetUi(); g_ui.view = View::Debloat; d.Shot("debloat"); }
        if (want("category"))
        {
            ResetUi(); g_ui.view = View::Category; g_ui.cat = Category::Privacy; d.Shot("02-privacy");
        }
        if (want("expanded"))
        {
            ResetUi(); g_ui.view = View::Category; g_ui.cat = Category::Privacy;
            int i = FirstRow([](const Row& r) { return r.t->cat == Category::Privacy && r.t->apply.size() >= 3 && r.state == State::Partial; });
            if (i < 0) i = FirstRow([](const Row& r) { return r.t->cat == Category::Privacy && r.t->apply.size() >= 3; });
            g_ui.expanded = i;
            g_ui.scrollToRow = i;
            d.Frame(3);
            d.Shot("03-privacy-expanded");
        }
        if (want("ai")) { ResetUi(); g_ui.view = View::Category; g_ui.cat = Category::AI; d.Shot("04-ai"); }
        if (want("security"))
        {
            ResetUi(); g_ui.view = View::Category; g_ui.cat = Category::Security;
            g_ui.expanded = FirstRow([](const Row& r) { return r.t->cat == Category::Security && !r.t->warning.empty(); });
            g_ui.scrollToRow = g_ui.expanded;
            d.Frame(3);
            d.Shot("05-security-warning");
        }
        if (want("pending"))
        {
            ResetUi(); g_app.StagePreset(kPresets[0]);
            g_ui.view = View::Category; g_ui.cat = Category::Privacy;
            d.Shot("06-pending");
        }
        if (want("review"))
        {
            ResetUi(); g_app.StagePreset(kPresets[1]);
            int r = FirstRow([](const Row& x) { return x.t->tier == Tier::Destructive && g_app.CanToggle(x) && x.state != State::Applied; });
            if (r >= 0) g_app.rows[r].pending = 1;
            g_ui.view = View::Overview;
            g_ui.dialog = Dialog::Review; g_ui.applyOpt.restorePoint = true; g_ui.applyOpt.restartExplorer = true;
            d.Shot("07-review");
        }
        if (want("summary"))
        {
            ResetUi();
            g_app.summary.valid = true; g_app.summary.applied = 23; g_app.summary.reverted = 2; g_app.summary.failed = 1;
            g_app.summary.restorePoint = true; g_app.summary.restorePointOk = true; g_app.summary.needExplorer = true;
            g_app.summary.failures.push_back({ "Turn off Microsoft Defender", "change config: error 5: Access is denied. (Tamper Protection is on)" });
            g_ui.dialog = Dialog::Summary;
            d.Shot("08-summary");
            g_app.summary = {};
        }
        if (want("toolkit")) { ResetUi(); g_ui.view = View::Toolkit; d.Shot("09-toolkit"); }
        if (want("preview"))
        {
            ResetUi(); g_app.StagePreset(kPresets[3]);
            g_ui.view = View::Preview; g_ui.previewAfter = true;
            d.Shot("10-preview-after");
            g_ui.previewAfter = false;
            d.Shot("11-preview-now");
        }
        if (want("activity")) { ResetUi(); g_ui.view = View::Activity; d.Shot("12-activity"); }
        if (want("settings")) { ResetUi(); g_ui.view = View::Settings; d.Shot("13-settings"); }
        if (want("look")) { ResetUi(); g_ui.view = View::Look; d.Shot("16-look"); g_ui.dialog = Dialog::LookConsent; d.Shot("17-look-consent"); }
        if (want("bench"))
        {
            ResetUi(); g_ui.view = View::Bench;
            if (!g_app.haveBefore)
            {
                g_app.StartBench(false); d.WaitFor([] { return !g_app.Busy(); }, 90);
                g_app.StartBench(true); d.WaitFor([] { return !g_app.Busy(); }, 90);
                g_app.StartFpsTest(); d.WaitFor([] { return !g_app.Busy(); }, 60);
            }
            d.Frame(3);
            d.Shot("18-bench");
        }
        if (want("search")) { ResetUi(); strcpy_s(g_ui.search, "telemetry"); g_ui.view = View::Search; d.Shot("14-search"); }
        if (want("themes"))
        {
            const int saved = g_set.theme;
            for (int t = 1; t < kThemeCount; t++)
            {
                ResetUi(); g_set.theme = t;
                g_ui.view = t % 2 ? View::Overview : View::Category; g_ui.cat = Category::Interface;
                d.Shot(Fmt("15-theme-%s", Lower(kThemes[t].name).c_str()).c_str());
            }
            g_set.theme = saved;
        }
        ResetUi();
    }

    // End-to-end: drive the real UI with synthetic input against the sandboxed demo engine.
    void UiTest(Driver& d)
    {
        d.Log("== UI test (demo sandbox: HKCU\\Software\\XO-Demo, nothing on the system changes) ==");
        ResetUi();
        d.Frame(4);
        d.Check(d.Click("nav:tune"), "open the Tune workspace");
        d.Check(d.Click("nav:cat0"), "choose Privacy");
        d.Check(g_ui.view == View::Category && g_ui.cat == Category::Privacy, "Privacy page opens");

        const int idx = FirstRow([](const Row& r) {
            return r.t->cat == Category::Privacy && r.state == State::NotApplied && r.t->tier == Tier::Recommended && !r.oneWay;
        });
        d.Check(idx >= 0, "found a Privacy tweak that is not applied");
        if (idx < 0) return;
        const std::string id = g_app.rows[idx].t->id;
        d.Log("    using tweak " + id);

        d.Check(d.Click("row:" + id), "click the row to expand it");
        d.Check(g_ui.expanded == idx, "row expands");
        d.Shot("ui-01-expanded");
        d.Check(d.Click("row:" + id), "click again to collapse");
        d.Check(g_ui.expanded == -1, "row collapses");

        d.Check(d.Click("sw:" + id), "flip the switch");
        d.Check(g_app.rows[idx].pending == 1, "switch stages an apply");
        d.Shot("ui-02-staged");
        d.Check(d.Click("sw:" + id), "flip it back");
        d.Check(g_app.rows[idx].pending == 0, "switch un-stages");
        d.Click("sw:" + id);

        d.Check(d.RightClick("row:" + id), "right-click the row");
        d.Check(ui::HasMark("menu:Stage: apply"), "row menu opens");
        d.Shot("ui-02b-row-menu");
        d.Check(d.Click("menu:Clear staged change"), "row menu: clear staged change");
        d.Check(g_app.rows[idx].pending == 0, "menu clears the staged change");
        d.RightClick("row:" + id);
        d.Check(d.Click("menu:Stage: apply"), "row menu: stage apply");
        d.Check(g_app.rows[idx].pending == 1, "menu stages an apply");
        d.MouseAway();
        d.Check(d.Click("btn:##discard"), "Discard in the action bar");
        d.Check(g_app.PendingCount() == 0, "Discard clears pending changes");
        d.Click("sw:" + id);

        d.Check(d.Click("btn:##apply"), "Review & apply");
        d.Check(g_ui.dialog == Dialog::Review, "review dialog opens");
        d.Shot("ui-03-review");
        d.Check(d.Click("btn:##cancel"), "Cancel the review");
        d.Check(g_ui.dialog == Dialog::None && g_app.rows[idx].pending == 1, "cancel keeps the change staged");
        d.Click("btn:##apply");
        d.Check(d.Click("btn:##go"), "Apply in the review dialog");
        const bool finished = d.WaitFor([] { return !g_app.Busy(); }, 30);
        d.Check(finished, "apply job finishes");
        d.WaitFor([] { return g_ui.dialog == Dialog::Summary; }, 5);
        d.Check(g_ui.dialog == Dialog::Summary, "summary dialog shows");
        d.Shot("ui-04-summary");
        d.Check(g_app.rows[idx].state == State::Applied, "tweak reads Applied after apply (state = " + std::string(StateLabel(g_app.rows[idx].state)) + ")");
        d.Check(g_app.summary.applied == 1 && g_app.summary.failed == 0, "summary counts 1 applied, 0 failed");
        d.Check(d.Click("btn:##done"), "Done");
        d.Check(g_ui.dialog == Dialog::None, "summary closes");

        // revert through the switch
        d.Check(d.Click("sw:" + id), "flip the applied switch off");
        d.Check(g_app.rows[idx].pending == -1, "switch stages a revert");
        d.Click("btn:##apply");
        d.Click("btn:##go");
        d.WaitFor([] { return !g_app.Busy(); }, 30);
        d.WaitFor([] { return g_ui.dialog == Dialog::Summary; }, 5);
        d.Check(g_app.rows[idx].state == State::NotApplied, "tweak reads Not applied after revert (state = " + std::string(StateLabel(g_app.rows[idx].state)) + ")");
        d.Click("btn:##done");

        // apply again, then undo the session from Activity
        d.Click("sw:" + id);
        d.Click("btn:##apply");
        d.Click("btn:##go");
        d.WaitFor([] { return !g_app.Busy(); }, 30);
        d.WaitFor([] { return g_ui.dialog == Dialog::Summary; }, 5);
        d.Click("btn:##done");
        d.Check(g_app.rows[idx].state == State::Applied, "applied again");
        d.Check(d.Click("nav:ac"), "open Activity");
        d.Check(g_ui.view == View::Activity && !g_app.sessions.empty(), "Activity lists the sessions");
        d.Shot("ui-05-activity");
        d.Check(d.Click("btn:##undo"), "Undo on the newest session");
        d.Check(g_ui.dialog == Dialog::UndoConfirm, "undo confirmation opens");
        d.Check(d.Click("btn:##go"), "confirm undo");
        d.WaitFor([] { return !g_app.Busy(); }, 30);
        d.WaitFor([&] { return g_app.scanned && g_app.rows[idx].state == State::NotApplied; }, 10);
        d.Check(g_app.rows[idx].state == State::NotApplied, "undo restores the previous state (state = " + std::string(StateLabel(g_app.rows[idx].state)) + ")");
        d.WaitFor([] { return g_ui.dialog == Dialog::Summary; }, 5);
        d.Click("btn:##done");

        // presets + filters + search + hide applied
        d.Check(d.Click("nav:ov"), "open Overview");
        const int before = g_app.PendingCount();
        d.Check(d.Click("preset:essentials"), "stage the Essentials preset");
        d.Check(g_app.PendingCount() > before, "preset stages changes");
        d.Click("btn:##discard");
        d.Check(d.Click("nav:tune"), "return to Tune");
        d.Check(d.Click("nav:cat9"), "choose Security");
        d.Check(d.Click("btn:##tf3"), "filter: risky only");
        bool onlyRisky = true;
        for (const Row& r : g_app.rows) (void)r;
        d.Check(g_ui.tierFilter == 3, "risky filter selected");
        d.Shot("ui-06-risky-filter");
        d.Click("btn:##tf0");
        d.Check(d.Click("chk:##hideapplied"), "toggle Hide applied");
        d.Check(g_ui.hideApplied, "hide applied is on");
        d.Click("chk:##hideapplied");
        (void)onlyRisky;

        // destructive review needs the acknowledgement
        int risky = FirstRow([](const Row& r) { return r.t->tier == Tier::Destructive && g_app.CanToggle(r) && r.state != State::Applied; });
        if (risky >= 0)
        {
            g_app.rows[risky].pending = 1;
            d.Frame(3);
            d.Click("btn:##apply");
            d.Check(g_ui.dialog == Dialog::Review, "review opens for a risky change");
            d.Click("btn:##go");
            d.Check(!g_app.Busy() && g_ui.dialog == Dialog::Review, "Apply is blocked until the risk box is ticked");
            d.Click("chk:##ack");
            d.Check(g_ui.ackDestructive, "risk acknowledgement ticks");
            d.Click("btn:##cancel");
            g_app.ClearPending();
        }

        // benchmark: before -> after -> diff, and the FPS test
        d.Check(d.Click("nav:bn"), "open Benchmark");
        d.Check(g_ui.view == View::Bench, "Benchmark page opens");
        d.Check(d.Click("btn:##tbefore"), "Test before");
        d.WaitFor([] { return g_app.job.kind == JobKind::Bench; }, 3);
        d.Shot("ui-08-bench-running");
        d.Check(d.WaitFor([] { return !g_app.Busy(); }, 90), "Test before finishes");
        d.Check(g_app.haveBefore, "before snapshot saved");
        d.Check(d.Click("btn:##tafter"), "Test after (now)");
        d.Check(d.WaitFor([] { return !g_app.Busy(); }, 90), "Test after finishes");
        d.Check(g_app.haveAfter && !bench::Diff(g_app.benchBefore, g_app.benchAfter).empty(), "diff table has rows");
        d.Frame(3);
        d.Shot("ui-09-bench-diff");
        d.Check(d.Click("btn:##fps"), "Run FPS test");
        d.Check(d.WaitFor([] { return !g_app.Busy(); }, 60), "FPS test finishes");
        d.Check(g_app.haveFps && g_app.benchFps.Find("fps_avg") && g_app.benchFps.Find("fps_avg")->available, "FPS result available");

        // X-Lite look: one click (sandboxed: nothing is downloaded or installed)
        d.Check(d.Click("nav:lk"), "open X-Lite look");
        d.Check(g_ui.view == View::Look, "X-Lite look page opens");
        d.Check(d.Click("seg:##wallpaper:1"), "select the X-Lite wallpaper");
        d.Check(d.Click("seg:##pointers:2"), "select Dark Elegant pointers");
        d.Check(d.Click("btn:##applyappearance"), "apply desktop appearance in the sandbox");
        d.Check(d.WaitFor([] { return !g_app.Busy(); }, 5), "appearance apply finishes");
        d.Check(g_app.appearanceResult.ok && g_app.appearanceResult.perTool.size() == 2, "wallpaper and pointer selections apply independently");
        d.Shot("ui-10-look");
        d.Check(d.Click("seg:##look-section:1"), "open the Desktop tools section");
        d.Check(d.Click("btn:##lookgo"), "Set up the X-Lite look");
        d.Check(g_ui.dialog == Dialog::LookConsent, "consent dialog lists what will be installed");
        d.Shot("ui-11-look-consent");
        d.Check(d.Click("btn:##go"), "Install and apply");
        d.Check(d.WaitFor([] { return !g_app.Busy(); }, 60), "look setup finishes");
        bool selectionApplied = true;
        for (int i = 0; i < (int)look::Comp::Count; i++)
        {
            const auto expected = g_app.lookPick[i] ? look::Status::Configured : look::Status::NotInstalled;
            selectionApplied &= g_app.lookState[i].status == expected;
        }
        d.Check(g_app.lookOk && selectionApplied, "the selected components read as set up");
        d.Shot("ui-12-look-done");
        d.Check(d.Click("btn:##lookremove"), "Remove what XO installed");
        d.Check(d.WaitFor([] { return !g_app.Busy(); }, 60), "removal finishes");
        bool none = true;
        for (const auto& s : g_app.lookState) none &= s.status == look::Status::NotInstalled;
        d.Check(none, "everything is removed again");

        // Debloat uses the same staging and risk review as other destructive changes.
        d.Check(d.Click("nav:db"), "open Debloat");
        d.Check(g_ui.view == View::Debloat, "Debloat page opens");
        d.Check(d.Click("sw:debloat-camera"), "select Camera only");
        d.Check(g_app.PendingIds() == std::vector<std::string>{ "debloat-camera" }, "only Camera is staged");
        d.Shot("ui-debloat");
        d.Check(d.Click("btn:##apply"), "review selected app removal");
        d.Check(g_ui.dialog == Dialog::Review, "app removal opens the review");
        d.Click("btn:##cancel");
        g_app.ClearPending();

        // Preview follows the switches in both comparison modes and renders them before applying changes.
        d.Check(d.Click("nav:pv"), "open Desktop Preview");
        d.Check(d.Click("seg:##pmode:0") && !g_ui.previewAfter, "show current desktop preview");
        d.Shot("ui-preview-current");
        g_app.StagePreset(kPresets[3]);
        d.Frame(3);
        d.Check(d.Click("seg:##pmode:1") && g_ui.previewAfter, "show proposed desktop changes");
        d.Check(d.Click("seg:##preview-surface:1"), "show the X-Lite Start reference");
        d.Shot("ui-preview-proposed");
        g_app.ClearPending();

        // settings: theme switch
        d.Check(d.Click("nav:st"), "open Settings");
        const int theme = g_set.theme;
        d.Check(d.Click("theme:4"), "choose the Paper theme");
        d.Check(g_set.theme == 4, "theme changes");
        d.Shot("ui-07-paper-settings");
        const int accent = g_set.accent;
        g_set.accent = 1;
        d.Check(d.Click("theme:5"), "select Monochrome");
        d.Check(g_set.theme == 5 && P.accent == IM_COL32(244, 244, 244, 255),
                "Monochrome stays neutral with a saved color accent");
        d.Shot("ui-settings-monochrome");
        g_set.accent = accent;
        g_set.theme = theme;

        d.Check(d.Click("nav:tune"), "open Tune to check scrolling");
        d.Check(d.Click("nav:cat0"), "open the Privacy cards");
        ImRect initial;
        if (ui::FindMark("row:" + id, initial))
        {
            ImGui::GetIO().AddMousePosEvent(initial.GetCenter().x, initial.GetCenter().y);
            d.Frame(2);
            ImGui::GetIO().AddMouseWheelEvent(0.0f, -8.0f);
            d.Frame(6);
            ImRect moved;
            d.Check(!ui::FindMark("row:" + id, moved) || moved.Min.y < initial.Min.y,
                    "wheel scrolls the page with the scrollbar hidden");
        }
        else d.Check(false, "first Privacy card is visible before scrolling");

        // search
        strcpy_s(g_ui.search, "recall");
        g_ui.view = View::Search;
        d.Frame(3);
        d.Check(ui::HasMark("row:recall-off") || ui::HasMark("row:recall"), "search finds the Recall tweak");
        ResetUi();
    }
}

// ---------------------------------------------------------------------------------------------------
int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int showCmd)
{
    std::vector<std::wstring> args = Args();
    if (Has(args, L"--startup-restore")) return Startup::RunHelper();
    if (cli::IsCliInvocation(args)) return cli::Run(args, true);

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const std::wstring shotDir = Arg(args, L"--shot");
    const std::wstring uitestDir = Arg(args, L"--uitest");
    const bool offscreen = !shotDir.empty() || !uitestDir.empty();
    // Off-screen runs use the sandboxed demo unless --real is given (screenshots of this PC's real,
    // read-only scan). The UI test always uses the sandbox because it applies changes.
    const bool real = Has(args, L"--real") && uitestDir.empty();
    const bool demo = Has(args, L"--demo") || (offscreen && !real);
    if (offscreen || Has(args, L"--demo")) g_noPersist = true;
    if (Has(args, L"--demo-reset") || (offscreen && demo))
    {
        WipeSandbox(L"Software\\XO-Demo");
        WIN32_FIND_DATAW fd;
        for (const wchar_t* k : { L"before", L"after", L"fps" }) DeleteFileW((AppDataDir() + L"\\DemoBench\\" + k + L".xob").c_str());
        const std::wstring jd = AppDataDir() + L"\\DemoJournal\\";
        HANDLE h = FindFirstFileW((jd + L"*.xoj").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE)
        {
            do DeleteFileW((jd + fd.cFileName).c_str()); while (FindNextFileW(h, &fd));
            FindClose(h);
        }
    }

    LoadSettings();
    if (offscreen) { g_set = Settings{}; }
    if (!Arg(args, L"--theme").empty()) g_set.theme = _wtoi(Arg(args, L"--theme").c_str());
    ApplyTheme();

    if (!gfx::Init())
    {
        MessageBoxW(nullptr, L"XO needs Direct3D 11 (any GPU or the built-in software renderer).", L"XO", MB_ICONERROR);
        return 1;
    }

    int width = g_set.winW >= 960 ? g_set.winW : 1280, height = g_set.winH >= 620 ? g_set.winH : 820;
    float forcedDpi = 0;
    if (offscreen)
    {
        width = 1280; height = 820; forcedDpi = 1.0f;
        std::wstring size = Arg(args, L"--size");
        if (!size.empty()) swscanf_s(size.c_str(), L"%dx%d", &width, &height);
        std::wstring sc = Arg(args, L"--scale");
        if (!sc.empty()) forcedDpi = (float)_wtof(sc.c_str());
    }

    AppWindow win;
    if (!win.Create(L"XO Optimizer", width, height, offscreen, forcedDpi)) { gfx::Shutdown(); return 1; }
    const bool intro = !offscreen && !demo && !Has(args, L"--resume-workspace") && !Has(args, L"--bench-after");
    const bool checkStartup = intro && g_set.restorePoint;
    Startup startup(checkStartup);
    const ULONGLONG started = GetTickCount64();
    ULONGLONG finished = 0;
    bool announced = false;
    win.onDraw = [&] {
        const ULONGLONG now = GetTickCount64();
        const StartupState state = startup.State();
        if (intro)
        {
            if (!finished && Startup::Finished(state)) finished = now;
            const bool animate = ui::MotionEnabled();
            if (!finished || (animate && (now - started < 840 || now - finished < 250)))
            {
                views::DrawStartup(win, state, (float)(now - started) / 1000.f, &startup);
                return;
            }
            if (checkStartup && !announced)
            {
                const bool warning = state == StartupState::Unavailable || state == StartupState::Declined;
                g_app.Log(warning ? LogLevel::Warn : LogLevel::Info,
                          state == StartupState::Skipped ? "Startup restore-point check skipped." : Startup::Message(state));
                announced = true;
            }
        }
        views::DrawFrame(win);
        if (intro && ui::MotionEnabled() && finished)
        {
            const ULONGLONG fadeStart = (std::max)(started + 840, finished + 250);
            const float remaining = 1.f - (float)(now - fadeStart) / 180.f;
            if (remaining > 0)
            {
                ImGui::GetForegroundDrawList()->AddRectFilled(ImVec2(0, 0), ImGui::GetIO().DisplaySize,
                    ui::A(P.bg, 0.65f * remaining));
                win.RequestFrames(2);
            }
        }
    };

    g_app.Init(demo, win.hwnd);
    g_app.StartScan();
    std::wstring stage = Arg(args, L"--stage");
    g_app.autoAfter = Has(args, L"--bench-after");
    std::wstring open = Arg(args, L"--open");
    if (Has(args, L"--debloat")) g_ui.view = View::Debloat;
    if (!open.empty()) { g_ui.view = View::Category; g_ui.cat = (Category)std::clamp(_wtoi(open.c_str()), 0, (int)Category::Count - 1); }

    int rc = 0;
    if (offscreen)
    {
        ui::instant = true;
        ui::recordMarks = true;
        Driver d{ win, offscreen && !shotDir.empty() ? shotDir : uitestDir };
        EnsureDir(d.dir);
        d.Frame(2);
        const bool scanned = d.WaitFor([] { return g_app.scanned && !g_app.Busy(); }, 60);
        d.Check(scanned, "initial scan finishes");
        if (!shotDir.empty()) Scenes(d, U(Arg(args, L"--scene")));
        if (!uitestDir.empty()) UiTest(d);
        d.Log(Fmt("%d failure(s)", d.failures));
        WriteFileText(d.dir + (uitestDir.empty() ? L"\\shots.txt" : L"\\uitest.txt"), d.report);
        rc = d.failures ? 2 : 0;
    }
    else
    {
        if (g_set.maximized) win.Show(SW_SHOWMAXIMIZED);
        else win.Show(showCmd == SW_SHOWMINIMIZED ? SW_SHOWNORMAL : showCmd);
        bool staged = stage.empty();
        bool autoAfterStarted = !g_app.autoAfter;
        bool running = true;
        while (running)
        {
            if (!Pump()) break;
            if (!staged && g_app.scanned && !g_app.Busy())
            {
                std::vector<std::string> ids;
                for (const std::string& s : Split(U(stage), ',')) if (!Trim(s).empty()) ids.push_back(Trim(s));
                g_app.StageIds(ids, true);
                staged = true;
                win.RequestFrames(3);
            }
            if (!autoAfterStarted && g_app.scanned && !g_app.Busy())
            {
                autoAfterStarted = true;
                g_ui.view = View::Bench;
                g_app.Log(LogLevel::Info, "Resumed after restart: running Test after once Windows has settled");
                g_app.StartBench(true);
                win.RequestFrames(3);
            }
            if (win.frames > 0 || g_app.Busy()) win.Render();
            else MsgWaitForMultipleObjects(0, nullptr, FALSE, 500, QS_ALLINPUT);
            if (!IsWindow(win.hwnd)) break;
        }
        if (win.hwnd && IsWindow(win.hwnd))
        {
            WINDOWPLACEMENT wp{ sizeof(wp) };
            GetWindowPlacement(win.hwnd, &wp);
            g_set.maximized = wp.showCmd == SW_SHOWMAXIMIZED;
            const float dpi = win.dpi > 0 ? win.dpi : 1.0f;
            g_set.winW = (int)((wp.rcNormalPosition.right - wp.rcNormalPosition.left) / dpi);
            g_set.winH = (int)((wp.rcNormalPosition.bottom - wp.rcNormalPosition.top) / dpi);
        }
        SaveSettings();
    }

    views::ReleasePreview();
    g_app.Shutdown();
    win.Destroy();
    gfx::Shutdown();
    CoUninitialize();
    return rc;
}
