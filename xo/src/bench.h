// XO — benchmarks: a diagnostics snapshot of how busy Windows is at idle, how fast it responds and how
// steady a frame-rate stress test runs. "Test before" saves one, "Test after" saves another and diffs them.
//
// Honest by design: every metric is measured over several runs, its run-to-run spread is kept, and a change
// smaller than that spread (or a per-metric minimum) is reported as "no measurable change".
#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace xo::bench
{
    struct Metric
    {
        std::string id;         // stable key, e.g. "cpu_idle_avg"
        double      value = 0;  // median over runs
        double      spread = 0; // max - min over runs (0 for single-run / deterministic values)
        bool        available = false;
        std::string note;       // why unavailable, or extra info
    };

    struct MetricDef
    {
        const char* id;
        const char* label;
        const char* unit;       // "%", "MB", "ms", "fps", "" ...
        const char* group;      // "Background activity", "Memory", ...
        bool        lowerIsBetter;
        double      minDelta;   // smallest absolute change that can count as real
        double      minPct;     // ... and smallest relative change (percent of the before value)
        int         decimals;
    };
    const std::vector<MetricDef>& Defs();
    const MetricDef* Def(const std::string& id);

    enum class FrameProfile { Standard, Software, LegacySoftware };

    struct Snapshot
    {
        std::string  kind;      // "before", "after", "fps"
        std::string  stamp;     // 2026-11-24 03:14:07
        std::string  os;
        uint32_t     build = 0;
        bool         elevated = false;
        int          runs = 0;
        int          idleSeconds = 0;
        bool         settled = false;   // the system reached idle before measuring
        std::string  appliedTweaks;     // comma-separated ids that were applied at capture time
        std::vector<Metric> metrics;
        std::vector<float>  frameTimes; // ms, last FPS run (for the graph)
        int                 gpuLoad = 0;    // frame-test load level used (same level => comparable FPS)
        FrameProfile        frameProfile = FrameProfile::Standard;
        const Metric* Find(const std::string& id) const;
    };

    struct Options
    {
        int  idleSeconds = 30;          // per run
        int  runs = 2;
        bool frameTest = true;
        int  frameSeconds = 12;         // per run
        bool waitForIdle = true;        // wait (max ~3 min) for CPU to settle first
        int  gpuLoad = 0;               // frame-test pixel work; 0 = calibrate to ~6 ms frames (store it, reuse for "after")
        std::atomic<bool>* cancel = nullptr;
        // progress 0..1, phase text, live value (CPU % or FPS) for the UI's sparkline
        std::function<void(float, const std::string&, float)> progress;
    };

    // Full diagnostics (+ optional frame test). Runs on a worker thread; takes idleSeconds*runs + frame test.
    Snapshot Capture(const Options& o, const std::string& kind, const std::string& appliedTweaks);
    // Frame-rate stress test only.
    Snapshot FrameTest(const Options& o);

    std::wstring Dir();                                         // %APPDATA%\XO\Bench (or the override)
    void SetDir(const std::wstring& dir);
    std::wstring PathFor(const std::string& kind);              // Dir()\<kind>.xob
    bool Save(const Snapshot& s, const std::wstring& file);
    bool Load(const std::wstring& file, Snapshot& s);
    std::string ToJson(const Snapshot& s);

    enum class Verdict : uint8_t { Better, Worse, Same, Unavailable };
    struct DiffRow
    {
        const MetricDef* def = nullptr;
        const Metric* before = nullptr;
        const Metric* after = nullptr;
        double delta = 0, pct = 0;
        Verdict v = Verdict::Unavailable;
    };
    std::vector<DiffRow> Diff(const Snapshot& before, const Snapshot& after);
    std::string DiffJson(const Snapshot& before, const Snapshot& after);
    std::string FormatValue(const MetricDef& d, double v);
}
