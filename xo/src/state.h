// XO — application state: catalog + live state of every tweak, pending changes, and the background
// worker that scans / applies / undoes (the UI thread never touches the system).
#pragma once
#include "bench.h"
#include "catalog.h"
#include "look.h"
#include "engine.h"
#include "journal.h"
#include <atomic>
#include <string>
#include <vector>

namespace xo
{
    struct Row
    {
        const Tweak*        t = nullptr;
        State               state = State::Unknown;
        std::vector<Probe>  probes;
        bool                needsAdmin = false;
        bool                oneWay = false;
        int                 pending = 0;            // +1 apply, -1 revert, 0 none
        bool                lastFailed = false;
        std::string         lastError;
    };

    enum class LogLevel : uint8_t { Info, Step, Ok, Warn, Error };
    struct LogLine { std::string time, text; LogLevel level = LogLevel::Info; };

    enum class JobKind : uint8_t { None, Scan, Apply, Undo, Explorer, Bench, Fps, Look, Appearance };

    struct JobStatus
    {
        JobKind     kind = JobKind::None;
        int         done = 0, total = 0;
        std::string current;            // tweak / step in progress
        bool        cancelling = false;
    };

    struct ApplySummary
    {
        bool        valid = false;
        bool        wasUndo = false;
        int         applied = 0, reverted = 0, failed = 0, skipped = 0, blocked = 0;
        bool        cancelled = false;
        bool        needReboot = false, needExplorer = false, needSignout = false;
        bool        restorePoint = false;       // one was requested
        bool        restorePointOk = false;
        std::string restorePointError;
        std::wstring journal;
        std::vector<std::pair<std::string, std::string>> failures;     // tweak name, error
        std::vector<std::pair<std::string, std::string>> blockedByWindows;  // tweak name, why (Tamper Protection, protected service/task)
    };

    struct ApplyOptions
    {
        bool restorePoint = true;
        bool restartExplorer = true;
        bool force = false;         // close an app's running instances before removing it, then retry
    };

    class App
    {
    public:
        std::vector<Tweak>  catalog;
        std::vector<Row>    rows;
        std::vector<LogLine> log;
        JobStatus           job;
        ApplySummary        summary;

        // Benchmarks
        bench::Snapshot     benchBefore, benchAfter, benchFps;
        bool                haveBefore = false, haveAfter = false, haveFps = false;
        std::string         benchPhase;
        float               benchProgress = 0;
        std::vector<float>  benchLive;          // live CPU % / FPS samples for the sparkline
        bool                benchLiveIsFps = false;
        int                 benchMode = 1;      // 0 quick, 1 standard, 2 thorough
        bool                autoAfter = false;  // started with --bench-after (resume after restart)

        // X-Lite look (third-party tools)
        look::CompState     lookState[(int)look::Comp::Count];
        bool                lookPick[(int)look::Comp::Count] = { true, true, true };
        bool                lookTweaks = true;  // also apply the native look tweaks (taskbar left, dark mode...)
        std::string         lookPhase;
        float               lookProgress = 0;
        bool                lookDone = false, lookOk = false, lookWasRemove = false;
        std::vector<std::pair<std::string, std::string>> lookResult;
        void RefreshLook();
        void StartLook(bool install);
        look::AppearanceAssets appearanceAssets;
        look::Appearance currentAppearance;
        look::Result appearanceResult;
        void StartAppearance(const look::Appearance& selection);
        std::vector<JournalSession> sessions;
        bool                scanned = false;
        std::string         scanStamp;
        bool                demo = false;           // sandboxed demo: fake 25H2, nothing touches the system
        std::wstring        journalDir;

        void Init(bool demoMode, void* notifyHwnd);
        void Shutdown();
        void Pump();                                // drain worker events (UI thread, once per frame)

        // Jobs
        bool Busy() const { return job.kind != JobKind::None; }
        void StartScan();
        void StartApply(const ApplyOptions& opt);   // all pending rows
        void StartUndo(const std::wstring& journalFile);
        void StartRestartExplorer();
        void StartBench(bool after);                // Test before / Test after
        void StartFpsTest();
        void LoadBench();                           // read saved before/after/fps snapshots
        bool RestartForTestAfter(std::string& err); // RunOnce "XO --bench-after", then restart Windows
        void Cancel();
        void RefreshSessions();

        // Pending changes
        void SetPending(int row, int dir);
        void Toggle(int row);                       // flip the switch of a row
        bool SwitchOn(const Row& r) const;          // what the switch shows (state + pending)
        bool CanToggle(const Row& r) const;
        void ClearPending();
        int  PendingCount() const;
        int  PendingApply() const;
        int  PendingRevert() const;
        bool PendingNeedsAdmin() const;
        bool PendingHasDestructive() const;
        int  StagePreset(const PresetInfo& p);      // returns number of rows newly staged
        std::vector<std::string> PendingIds() const;
        void StageIds(const std::vector<std::string>& ids, bool apply);

        // Stats
        int  CountIn(Category c, int* applied = nullptr) const;
        int  Score() const;                         // 0..100: applied share of applicable tweaks (weighted by tier)
        int  CountState(State s) const;
        int  FindRow(const std::string& id) const;

        void Log(LogLevel lv, const std::string& text);

        struct Worker;
    private:
        Worker* w_ = nullptr;
    };

    extern App g_app;

    // ---- UI navigation state (shared by the views and the screenshot scenes) ----------------
    enum class View : uint8_t { Overview, Category, Toolkit, Preview, Activity, Settings, Search, Bench, Look, Debloat };
    enum class Dialog : uint8_t { None, Review, Progress, Summary, UndoConfirm, Elevate, LookConsent };

    struct UiState
    {
        View        view = View::Overview;
        Category    cat = Category::Privacy;
        char        search[128] = {};
        int         expanded = -1;              // row index
        int         tierFilter = 0;             // 0 all, 1 recommended, 2 aggressive, 3 destructive
        bool        hideApplied = false;
        Dialog      dialog = Dialog::None;
        bool        ackDestructive = false;
        ApplyOptions applyOpt;
        std::wstring undoFile;
        int         logFilter = 0;              // 0 all, 1 problems
        bool        previewAfter = true;
        float       scrollTo = -1;              // pending scroll for the list
        int         scrollToRow = -1;           // bring this row into view on the next frame
        int         wallpaperChoice = 0, pointerChoice = 0, lookSection = 0;
        bool        focusSearch = false;        // Ctrl+F
    };
    extern UiState g_ui;
}
