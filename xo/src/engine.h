// XO — execution + detection engine. Every system change goes through here.
//
// Native APIs only for state: registry (advapi32), services (registry read / SCM write),
// scheduled tasks (Task Scheduler 2.0 COM), packages (WinRT PackageManager). No command output
// is ever parsed, so detection works on every Windows display language.
//
// Sandbox mode maps every registry / service / task / package operation into
// HKCU\Software\XO-Test\... so the whole catalog can be exercised without touching the system.
#pragma once
#include "model.h"
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

namespace xo
{
    class Journal;

    enum class ProbeResult : uint8_t
    {
        Unobservable,   // cannot be read (command, access denied, not supported)
        Match,          // already in the wanted state
        Differs,        // not in the wanted state
        Absent,         // the thing it acts on does not exist (nothing to do)
    };

    struct Probe
    {
        ProbeResult r = ProbeResult::Unobservable;
        bool        error = false;      // the state exists but could not be read (access denied, unreadable)
        std::string current;            // human-readable current value ("1", "absent", "disabled" ...)
    };

    using LogFn = std::function<void(const std::string&)>;

    struct EngineOptions
    {
        bool               sandbox = false;
        std::wstring       sandboxKey = L"Software\\XO-Test";   // under HKCU
        std::wstring       backupDir;                           // empty = %ProgramData%\XO\Backups
        uint32_t           build = 0;                           // 0 = detect
    };

    class Engine
    {
    public:
        explicit Engine(EngineOptions opt = {});
        ~Engine();
        Engine(const Engine&) = delete;
        Engine& operator=(const Engine&) = delete;

        // Must be called on the thread that will use the engine (initialises COM there).
        bool  Init();

        // Re-reads installed / provisioned packages (one WinRT query). Called by Scan().
        void  RefreshPackages();
        bool  PackagesKnown() const { return pkgOk_; }

        Probe ProbeAction(const Action& a);
        State Detect(const Tweak& t, std::vector<Probe>* perAction = nullptr);

        // Executes one action. Records how to undo it into `journal` (may be null). Returns false + err on failure.
        bool  Run(const Action& a, Journal* journal, std::string& err, const LogFn& log);

        // After a Run() that returned false: true if Windows itself refused the change (Tamper
        // Protection, a protected service/task, Edge's region lock) rather than XO failing. Such
        // items are "blocked", not "failed" — the user can't fix them from XO and nothing is wrong.
        bool  LastActionBlockedByOS() const;

        // Expanded list of actions for a direction (handles F_REVERT_DELETES).
        static std::vector<Action> RevertActions(const Tweak& t);
        static bool NeedsAdmin(const Tweak& t);
        static std::string Describe(const Action& a);           // one line, e.g. HKLM\...\AllowTelemetry = 0 (DWORD)

        // System helpers (no-ops in sandbox mode)
        bool  CreateRestorePoint(const std::string& description, std::string& err);
        void  BroadcastSettingsChange();
        bool  SetWallpaper(const std::wstring& path, std::string& err);
        bool  ReloadCursors(std::string& err);
        bool  RestartExplorer(std::string& err);

        // Undo support used by Journal::Undo
        bool  RestoreRegValue(Hive h, const std::string& key, const std::string& name, uint32_t type, const std::vector<uint8_t>& data, std::string& err);
        bool  RestoreRegAbsent(Hive h, const std::string& key, const std::string& name, const std::string& topCreated, std::string& err);
        bool  RestoreRegKeyAbsent(Hive h, const std::string& key, std::string& err);
        bool  RestoreServiceStart(const std::string& name, uint32_t start, std::string& err, bool wasRunning = false);
        bool  RestoreTaskEnabled(const std::string& path, bool enabled, std::string& err);
        bool  UndoPerformancePlan(std::string& err);
        bool  RestoreTaskXml(const std::string& path, const std::wstring& xmlFile, std::string& err);

        const EngineOptions& Options() const { return opt_; }
        std::wstring BackupDir() const;
        std::atomic<bool>* cancel = nullptr;                    // checked by long-running actions
        bool applyForce = false;                                // opt-in: close an app's running instances before removing it, then retry

    private:
        struct Impl;
        EngineOptions opt_;
        std::unique_ptr<Impl> impl_;
        std::unordered_set<std::string> pkgInstalled_, pkgProvisioned_;
        bool pkgOk_ = false;
        bool pkgProvisionedOk_ = false;
        bool comInit_ = false;
    };
}
