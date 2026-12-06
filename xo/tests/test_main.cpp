// XO tests. Never elevated, never changes the system:
//  - every registry/service/task/package operation runs in the sandbox HKCU\Software\XO-Test
//  - the real system is only *read* (detection probes)
#include "bench.h"
#include "catalog.h"
#include "catalog_dsl.h"
#include "look.h"
#include "engine.h"
#include "journal.h"
#include "sandbox.h"
#include "sysinfo.h"
#include "util.h"
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>

using namespace xo;

static int g_pass = 0, g_fail = 0;
static std::vector<std::string> g_failures;

static void Check(bool ok, const std::string& what)
{
    if (ok) g_pass++;
    else { g_fail++; g_failures.push_back(what); printf("  FAIL %s\n", what.c_str()); }
}

static const wchar_t* kKey = L"Software\\XO-Test";

static bool HasOp(const Tweak& t, Op op)
{
    for (const Action& a : t.apply) if (a.op == op) return true;
    return false;
}

static bool ProbeOnlyDetect(const Tweak& t)
{
    if (t.detect.empty()) return false;
    for (const Action& a : t.detect) if (a.op == Op::RegSet || a.op == Op::RegDel || a.op == Op::SvcStart || a.op == Op::TaskDisable || a.op == Op::AppxRemove) return false;
    return true;
}

static void TestCatalog(const std::vector<Tweak>& cat)
{
    printf("[catalog] %zu tweaks\n", cat.size());
    auto probs = ValidateCatalog(cat);
    for (auto& p : probs) printf("  problem: %s\n", p.c_str());
    Check(probs.empty(), Fmt("catalog has no structural problems (%zu found)", probs.size()));
    Check(cat.size() >= 100, "catalog has at least 100 tweaks");

    int perCat[(int)Category::Count] = {};
    for (const Tweak& t : cat) perCat[(int)t.cat]++;
    for (int c = 0; c < (int)Category::Count; c++) Check(perCat[c] > 0, std::string("category has tweaks: ") + CatInfo((Category)c).label);

    for (int i = 0; i < kPresetCount; i++)
    {
        int n = 0;
        for (const Tweak& t : cat)
        {
            if (!InPreset(t, kPresets[i])) continue;
            n++;
            if (kPresets[i].bit == P_ESSENTIALS) Check(t.tier == Tier::Recommended && !OneWay(t), "Essentials only holds reversible Recommended tweaks: " + t.id);
            if (kPresets[i].bit) Check(t.tier != Tier::Destructive, std::string("no Destructive tweak in preset ") + kPresets[i].id + ": " + t.id);
        }
        Check(n > 0, std::string("preset is not empty: ") + kPresets[i].id);
        printf("  preset %-12s %d tweaks\n", kPresets[i].id, n);
    }
    for (const Tweak& t : cat)
        for (const Action& a : t.apply) Check(!Engine::Describe(a).empty(), "describe works: " + t.id);

    for (const Tweak& t : cat)
    {
        if (t.id == "taskbar-left" || t.id == "prtscn-clipboard")
            Check(!(t.presets & P_LOOK), "appearance setup keeps user choice: " + t.id);
        if (t.id == "ctx-powershell-admin" || t.id == "xlite-console" || t.id == "compact-mode")
            Check((t.presets & P_LOOK) != 0, "appearance setup includes " + t.id);
    }
}

static void TestBuildCompatibility(const std::vector<Tweak>& cat)
{
    struct Expected { const char* id; bool win10, win11_22h2, win11_23h2, win11_25h2; };
    const Expected expected[] = {
        { "news-and-interests-off", true, false, false, false },
        { "taskbar-cortana-off", true, false, false, false },
        { "taskbar-chat-off", false, true, false, false },
        { "taskbar-btns", true, true, true, true },
        { "widgets-off", false, true, true, true },
    };
    for (const Expected& row : expected)
    {
        const Tweak* found = nullptr;
        for (const Tweak& t : cat) if (t.id == row.id) { found = &t; break; }
        Check(found != nullptr, std::string("catalog entry exists: ") + row.id);
        if (!found) continue;
        Check(SupportsBuild(*found, 19045) == row.win10, std::string(row.id) + " on Windows 10 22H2");
        Check(SupportsBuild(*found, 22621) == row.win11_22h2, std::string(row.id) + " on Windows 11 22H2");
        Check(SupportsBuild(*found, 22631) == row.win11_23h2, std::string(row.id) + " on Windows 11 23H2");
        Check(SupportsBuild(*found, 26200) == row.win11_25h2, std::string(row.id) + " on Windows 11 25H2");
    }
}

static void TestDebloatSelection(const std::vector<Tweak>& cat)
{
    const Tweak* photos = nullptr;
    const Tweak* camera = nullptr;
    for (const Tweak& t : cat)
    {
        if (!(t.flags & F_APP_PICK)) continue;
        const bool desktopApp = t.id == "onedrive-remove" || t.id == "edge-remove";
        Check(t.apply.size() == 1 && t.apply[0].op == (desktopApp ? Op::PowerShell : Op::AppxRemove),
            t.id + ": uses the expected removal action");
        if (desktopApp)
            Check(!t.detect.empty() && t.revert.empty(), t.id + ": detects removal and has no automatic reinstall");
        for (int i = 0; i < kPresetCount; i++)
            Check(!InPreset(t, kPresets[i]), t.id + ": requires direct selection");
        if (t.id == "debloat-photos") photos = &t;
        if (t.id == "debloat-camera") camera = &t;
    }
    Check(photos && camera, "debloat test apps are listed");
    if (!photos || !camera) return;

    EngineOptions opt;
    opt.sandbox = true;
    opt.sandboxKey = kKey;
    WipeSandbox(kKey);
    Engine engine(opt);
    SeedBaseline(engine, *photos);
    SeedBaseline(engine, *camera);
    std::string err;
    Check(engine.Run(camera->apply[0], nullptr, err, nullptr), "remove only staged Camera in sandbox");
    engine.RefreshPackages();
    Check(engine.Detect(*camera) == State::NotPresent, "Camera was removed");
    Check(engine.Detect(*photos) == State::NotApplied, "unstaged Photos is still installed");
    WipeSandbox(kKey);
}

static void TestSandboxRoundTrip(const std::vector<Tweak>& cat)
{
    printf("[sandbox] apply / detect / undo / revert for every tweak in HKCU\\Software\\XO-Test\n");
    std::wstring tmp = AppDataDir() + L"\\TestJournal";
    EnsureDir(tmp);
    EngineOptions o;
    o.sandbox = true; o.sandboxKey = kKey; o.build = 26200; o.backupDir = tmp + L"\\Backups";
    Engine e(o);
    Check(e.Init(), "engine init");
    int checked = 0, exact = 0, skippedProbe = 0;
    for (const Tweak& t : cat)
    {
        WipeSandbox(kKey);
        SeedBaseline(e, t);
        e.RefreshPackages();
        const State s0 = e.Detect(t);
        if (ProbeOnlyDetect(t) && s0 == State::Unknown) { skippedProbe++; continue; }   // WOF / file / power probes: real system only
        Check(s0 == State::NotApplied, t.id + ": baseline reads Not applied (got " + StateLabel(s0) + ")");
        const auto snap0 = SnapshotSandbox(kKey);

        Journal j;
        Check(j.Open(tmp, "test " + t.id), t.id + ": journal opens");
        j.BeginTweak(t.id, true);
        bool ok = true;
        for (const Action& a : t.apply)
        {
            std::string err;
            if (!e.Run(a, &j, err, nullptr)) { ok = false; Check(false, t.id + ": apply action failed: " + Engine::Describe(a) + " - " + err); }
        }
        j.Close();
        SimulateCommandEffects(e, t, true);
        e.RefreshPackages();
        const State s1 = e.Detect(t);
        Check(ok && (s1 == State::Applied || s1 == State::NotPresent), t.id + ": reads Applied after apply (got " + StateLabel(s1) + ")");

        // Undo through the journal
        int restored = 0, failed = 0, skipped = 0;
        Journal::Undo(j.File(), e, nullptr, restored, failed, skipped);
        Check(failed == 0, t.id + ": journal undo has no failures");
        e.RefreshPackages();
        const bool reversibleOps = !HasOp(t, Op::SvcDelete) && !HasOp(t, Op::AppxRemove) && !HasOp(t, Op::Cmd) && !HasOp(t, Op::PowerShell);
        if (reversibleOps)
        {
            const auto snap1 = SnapshotSandbox(kKey);
            const bool same = snap0 == snap1;
            Check(same, t.id + ": undo restores the exact previous registry state");
            if (!same)
            {
                std::set<std::string> a(snap0.begin(), snap0.end()), b(snap1.begin(), snap1.end());
                for (auto& x : a) if (!b.count(x)) printf("      missing after undo: %s\n", x.c_str());
                for (auto& x : b) if (!a.count(x)) printf("      extra after undo:   %s\n", x.c_str());
            }
            exact += same;
            const State s2 = e.Detect(t);
            Check(s2 == s0, t.id + ": state after undo equals state before (got " + StateLabel(s2) + ")");
        }

        // Revert to the Windows default through the catalog's revert list
        if (!OneWay(t))
        {
            WipeSandbox(kKey);
            SeedBaseline(e, t);
            std::string err;
            for (const Action& a : t.apply) e.Run(a, nullptr, err, nullptr);
            SimulateCommandEffects(e, t, true);
            bool rok = true;
            for (const Action& a : Engine::RevertActions(t))
                if (!e.Run(a, nullptr, err, nullptr)) { rok = false; Check(false, t.id + ": revert action failed: " + Engine::Describe(a) + " - " + err); }
            SimulateCommandEffects(e, t, false);
            e.RefreshPackages();
            const State s3 = e.Detect(t);
            Check(rok && s3 == State::NotApplied, t.id + ": revert undoes every applied action (got " + StateLabel(s3) + ")");
        }
        checked++;
    }
    WipeSandbox(kKey);
    printf("  %d tweaks round-tripped, %d restored byte-exact by undo, %d need the real system to observe (probe-only)\n", checked, exact, skippedProbe);
}

static void TestJournalEscaping()
{
    printf("[journal] escaping and multi-value undo\n");
    EngineOptions o; o.sandbox = true; o.sandboxKey = kKey; o.build = 26200;
    Engine e(o);
    e.Init();
    WipeSandbox(kKey);
    // prior values with tabs, newlines, backslashes and unicode in names and data
    Action prior;
    prior.op = Op::RegSet; prior.hive = Hive::HKCU; prior.key = "Weird\\Key\tWith\\Tab"; prior.name = "na\\me\nline"; prior.type = RegType::Sz; prior.str = "va\tl\\ue \xC3\xA9\xE2\x86\x92";
    std::string err;
    e.Run(prior, nullptr, err, nullptr);
    const auto snap0 = SnapshotSandbox(kKey);
    std::wstring tmp = AppDataDir() + L"\\TestJournal";
    Journal j;
    j.Open(tmp, "escape test \t\\ \n");
    Action a = prior; a.str = "changed";
    Action b; b.op = Op::RegSet; b.hive = Hive::HKLM; b.key = "Deep\\New\\Path\\That\\Did\\Not\\Exist"; b.name = "X"; b.type = RegType::MultiSz; b.str = "one\ntwo";
    Action c; c.op = Op::RegSet; c.hive = Hive::HKLM; c.key = "Deep\\New"; c.name = "Q"; c.type = RegType::Qword; c.num = 0x1122334455667788ull;
    Check(e.Run(a, &j, err, nullptr) && e.Run(b, &j, err, nullptr) && e.Run(c, &j, err, nullptr), "writes succeed");
    j.Close();
    int r = 0, f = 0, s = 0;
    Journal::Undo(j.File(), e, nullptr, r, f, s);
    Check(f == 0 && r == 3, Fmt("undo restored 3 records (restored %d, failed %d)", r, f));
    Check(SnapshotSandbox(kKey) == snap0, "undo removes created keys and restores escaped values exactly");
    auto sessions = Journal::List(tmp);
    bool found = false;
    for (auto& x : sessions) if (x.file == j.File()) { found = true; Check(x.undone, "session is marked undone"); }
    Check(found, "journal lists the session");
    JournalSession older, newer;
    older.stamp = newer.stamp = "2026-11-29 00:00:00";
    older.file = L"20261129-000000.xoj";
    newer.file = L"20261129-000000-2.xoj";
    older.created = 100;
    newer.created = 200;
    Check(Journal::NewestFirst(newer, older) && !Journal::NewestFirst(older, newer),
          "same-second undo sessions use creation order");
    WipeSandbox(kKey);
}

static void TestRealSystemReadOnly(const std::vector<Tweak>& cat)
{
    printf("[system] read-only detection on this PC (%s, %s)\n", Sys().Label().c_str(), Sys().elevated ? "elevated" : "not elevated");
    Engine e;
    Check(e.Init(), "engine init (real)");
    const ULONGLONG t0 = GetTickCount64();
    e.RefreshPackages();
    Check(e.PackagesKnown(), "installed packages can be listed (WinRT PackageManager)");
    int counts[6] = {};
    int unreadable = 0;
    for (const Tweak& t : cat)
    {
        std::vector<Probe> pr;
        State s = e.Detect(t, &pr);
        counts[(int)s]++;
        for (const Probe& p : pr) unreadable += p.current == "unreadable";
    }
    const double secs = (GetTickCount64() - t0) / 1000.0;
    printf("  applied %d, not applied %d, partial %d, not present %d, n/a %d, unknown %d  (%.2f s, %d unreadable probes)\n",
           counts[(int)State::Applied], counts[(int)State::NotApplied], counts[(int)State::Partial], counts[(int)State::NotPresent],
           counts[(int)State::NotApplicable], counts[(int)State::Unknown], secs, unreadable);
    Check(secs < 20.0, Fmt("full scan is fast (%.2f s)", secs));
    Check(counts[(int)State::NotApplied] + counts[(int)State::Applied] + counts[(int)State::Partial] > (int)cat.size() / 2, "most tweaks are observable on a real system");
}

static void TestBench()
{
    printf("[bench] diff logic, storage, and a real quick capture (read-only)\n");
    // diff: synthetic before/after with noise
    bench::Snapshot a, b;
    auto put = [](bench::Snapshot& s, const char* id, double v, double spread) { bench::Metric m; m.id = id; m.value = v; m.spread = spread; m.available = true; s.metrics.push_back(m); };
    put(a, "processes", 200, 2); put(b, "processes", 150, 2);       // clearly better
    put(a, "ram_used_mb", 4000, 30); put(b, "ram_used_mb", 4030, 25); // within noise
    put(a, "fps_avg", 200, 5); put(b, "fps_avg", 150, 5);           // clearly worse (higher is better)
    put(a, "cpu_idle_avg", 3.0, 2.5); put(b, "cpu_idle_avg", 1.0, 0.2); // change (2.0) smaller than spread (2.5) -> same
    auto rows = bench::Diff(a, b);
    auto verdict = [&](const char* id) { for (auto& r : rows) if (std::string(r.def->id) == id) return r.v; return bench::Verdict::Unavailable; };
    Check(verdict("processes") == bench::Verdict::Better, "fewer processes counts as better");
    Check(verdict("ram_used_mb") == bench::Verdict::Same, "a change inside the noise counts as no change");
    Check(verdict("fps_avg") == bench::Verdict::Worse, "lower FPS counts as worse");
    Check(verdict("cpu_idle_avg") == bench::Verdict::Same, "a change smaller than the run-to-run spread counts as no change");
    // storage round trip
    bench::SetDir(AppDataDir() + L"\\TestBench");
    a.kind = "before"; a.stamp = "2026-11-24 01:02:03"; a.os = "Test OS"; a.gpuLoad = 321; a.frameTimes = { 5.0f, 6.0f, 7.5f };
    a.frameProfile = bench::FrameProfile::Software;
    Check(bench::Save(a, bench::PathFor("t")), "snapshot saves");
    bench::Snapshot c;
    Check(bench::Load(bench::PathFor("t"), c) && c.metrics.size() == a.metrics.size() && c.gpuLoad == 321 && c.frameTimes.size() == 3 &&
          c.frameProfile == bench::FrameProfile::Software &&
          c.Find("processes") && fabs(c.Find("processes")->value - 200) < 1e-6, "snapshot loads back identically");
    Check(bench::DiffJson(a, b).find("\"verdict\": \"better\"") != std::string::npos, "diff JSON lists verdicts");
    b.gpuLoad = a.gpuLoad;
    rows = bench::Diff(a, b);
    Check(verdict("fps_avg") == bench::Verdict::Unavailable && verdict("processes") == bench::Verdict::Better,
          "different renderer profiles only suppress frame comparisons");
    b.frameProfile = a.frameProfile;
    rows = bench::Diff(a, b);
    Check(verdict("fps_avg") == bench::Verdict::Worse, "matching renderer profile and load allow frame comparisons");
    b.gpuLoad++;
    rows = bench::Diff(a, b);
    Check(verdict("fps_avg") == bench::Verdict::Unavailable, "different frame loads suppress frame comparisons");
    // real capture, short (reads counters only)
    bench::Options o; o.idleSeconds = 5; o.runs = 1; o.frameSeconds = 4; o.waitForIdle = false;
    const ULONGLONG t0 = GetTickCount64();
    bench::Snapshot s = bench::Capture(o, "test", "");
    printf("  quick capture took %.1f s\n", (GetTickCount64() - t0) / 1000.0);
    int avail = 0;
    for (const bench::Metric& m : s.metrics) avail += m.available;
    printf("  %d of %zu metrics measured\n", avail, s.metrics.size());
    for (const char* id : { "cpu_idle_avg", "processes", "services", "ram_used_mb", "launch_ms", "fileio_ms", "fps_avg", "fps_low1", "c_free_gb" })
    {
        const bench::Metric* m = s.Find(id);
        Check(m && m->available, std::string("metric measured: ") + id + (m && !m->note.empty() ? " (" + m->note + ")" : ""));
    }
    const bench::Metric* fps = s.Find("fps_avg");
    Check(fps && fps->value > 5 && fps->value < 5000, "FPS test gives a plausible frame rate");
    Check(s.gpuLoad > 0, "frame test calibrated a load level");
    bench::SetDir(L"");
}

static void TestLook()
{
    printf("[look] hashing, configs, sandboxed install/remove\n");
    // SHA-256 known answer: "abc"
    const std::wstring f = AppDataDir() + L"\\sha-test.txt";
    WriteFileText(f, "abc");
    Check(look::Sha256File(f) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "SHA-256 of \"abc\" matches the standard vector");
    DeleteFileW(f.c_str());
    for (int i = 0; i < (int)look::Comp::Count; i++)
    {
        const look::Package& p = look::Pkg((look::Comp)i);
        Check(std::string(p.url).rfind("https://", 0) == 0, std::string(p.name) + ": download is HTTPS");
        Check(strlen(p.sha256) == 64, std::string(p.name) + ": has a pinned SHA-256");
    }
    const std::string xml = look::OpenShellXml();
    Check(look::DefaultSelected(look::Comp::StartAllBack) == (Sys().build >= 22000), "Windows 11 defaults to StartAllBack");
    Check(look::DefaultSelected(look::Comp::OpenShell) == (Sys().build < 22000), "Windows 10 defaults to Open-Shell");
    Check(!look::DefaultSelected(look::Comp::ExplorerToolbar), "Windhawk toolbar setup requires opt-in");
    Check(!look::DefaultSelected(look::Comp::ExplorerMica), "Explorer toolbar Mica requires opt-in");
    Check(xml.find("<Settings component=\"StartMenu\"") != std::string::npos && xml.find("</Settings>") != std::string::npos && xml.find("Item22.Command=windows_security") != std::string::npos,
          "Open-Shell settings XML is complete");
    Check(look::BlurMicaIni().find("effect=1\r\n") != std::string::npos && look::BlurMicaIni().find("a=160") != std::string::npos, "ExplorerBlurMica config has X-Lite's values");
    std::string err;
    Check(!look::Download("http://example.com/x.exe", AppDataDir() + L"\\x.exe", nullptr, nullptr, err), "plain HTTP downloads are refused");

    bool realOwnership[(int)look::Comp::Count]{};
    for (int i = 0; i < (int)look::Comp::Count; i++) realOwnership[i] = look::Detect((look::Comp)i).byXO;

    look::SetSandbox(true);
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\XO-Demo\\Look");
    look::Options o; o.sandbox = true;
    look::Result r = look::Install(o);
    bool allSet = true;
    for (int i = 0; i < (int)look::Comp::Count; i++) allSet &= look::Detect((look::Comp)i).status == look::Status::Configured;
    Check(r.ok && allSet, "sandbox install sets up every component");
    look::Result r2 = look::Install(o);
    bool skipped = true;
    for (auto& t : r2.perTool) skipped &= t.second == "already set up";
    Check(r2.ok && skipped, "running it again changes nothing");
    look::Result r3 = look::Remove(o);
    bool gone = true;
    for (int i = 0; i < (int)look::Comp::Count; i++) gone &= look::Detect((look::Comp)i).status == look::Status::NotInstalled;
    Check(r3.ok && gone, "sandbox remove takes everything away again");
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\XO-Demo\\Look");
    look::SetSandbox(false);
    for (int i = 0; i < (int)look::Comp::Count; i++)
        Check(realOwnership[i] == look::Detect((look::Comp)i).byXO, "sandbox leaves real look ownership unchanged");
}

static void TestLookAppearance()
{
    const std::wstring journalDir = AppDataDir() + L"\\TestJournal";
    EngineOptions opt; opt.sandbox = true; opt.sandboxKey = kKey;
    WipeSandbox(kKey);
    Engine engine(opt);
    const auto pointers = look::ApplyAppearance({false, look::Pointer::WindowsDefault}, engine, journalDir);
    Check(pointers.ok && pointers.perTool.size() == 1, "pointer-only apply uses one session");
    const auto probeWallpaper = dsl::regSz(Hive::HKCU, R"(Control Panel\Desktop)", "Wallpaper", "XO demo wallpaper");
    Check(engine.ProbeAction(probeWallpaper).r == ProbeResult::Differs, "pointer-only apply preserves the wallpaper");
    const auto probePointer = dsl::regSz(Hive::HKCU, R"(Control Panel\Cursors)", "", "Windows Default");
    Check(engine.ProbeAction(probePointer).r == ProbeResult::Match, "Windows Default pointer scheme is recorded");
    const auto wallpaper = look::ApplyAppearance({true, look::Pointer::Keep}, engine, journalDir);
    Check(wallpaper.ok && wallpaper.perTool.size() == 1, "wallpaper-only apply uses one session");
    Check(engine.ProbeAction(probeWallpaper).r == ProbeResult::Match, "wallpaper choice is recorded");
    Check(engine.ProbeAction(probePointer).r == ProbeResult::Match, "wallpaper-only apply preserves the pointer scheme");

    int tested = 0;
    for (const auto& session : Journal::List(journalDir))
    {
        if (session.undone || (session.title != "X-Lite Wallpaper" && session.title != "X-Lite Pointer scheme")) continue;
        int restored = 0, failed = 0, skipped = 0;
        Check(Journal::Undo(session.file, engine, nullptr, restored, failed, skipped) && restored > 0,
              session.title + " can be undone");
        if (++tested == 2) break;
    }
    Check(tested == 2 && SnapshotSandbox(kKey).empty(), "undo removes the two appearance changes");
    WipeSandbox(kKey);
}

static void TestManifest()
{
    printf("[manifest] XO.exe never asks for elevation at launch\n");
    std::wstring exe = ExeDir() + L"\\XO.exe";
    if (!FileExists(exe)) { printf("  (XO.exe not next to the test binary; skipped)\n"); return; }
    HMODULE m = LoadLibraryExW(exe.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    Check(m != nullptr, "XO.exe loads as a resource module");
    if (!m) return;
    HRSRC r = FindResourceW(m, MAKEINTRESOURCEW(1), MAKEINTRESOURCEW(24));
    Check(r != nullptr, "XO.exe has an application manifest");
    if (r)
    {
        const char* data = (const char*)LockResource(LoadResource(m, r));
        std::string man(data, SizeofResource(m, r));
        Check(man.find("asInvoker") != std::string::npos, "manifest requests asInvoker");
        Check(man.find("requireAdministrator") == std::string::npos && man.find("highestAvailable") == std::string::npos, "manifest never requests elevation");
        Check(man.find("PerMonitorV2") != std::string::npos, "manifest is per-monitor DPI aware");
    }
    FreeLibrary(m);
}

int main()
{
    SetConsoleOutputCP(CP_UTF8);
    printf("XO tests - %s\n", NowStamp().c_str());
    std::vector<Tweak> cat = BuildCatalog();
    TestCatalog(cat);
    TestBuildCompatibility(cat);
    TestDebloatSelection(cat);
    TestSandboxRoundTrip(cat);
    TestJournalEscaping();
    TestRealSystemReadOnly(cat);
    TestBench();
    TestLook();
    TestLookAppearance();
    TestManifest();
    printf("\n%d passed, %d failed\n", g_pass, g_fail);
    if (g_fail)
    {
        printf("failures:\n");
        for (auto& f : g_failures) printf("  - %s\n", f.c_str());
    }
    return g_fail ? 1 : 0;
}
