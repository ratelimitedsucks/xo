// XO — core data model: what a tweak changes, how it is undone, how its current state is detected.
// Header-only and dependency-free so catalog files compile on their own.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace xo
{
    enum class Hive : uint8_t { HKLM, HKCU };
    enum class RegType : uint8_t { Dword, Qword, Sz, ExpandSz, MultiSz, Binary };   // Binary: str = hex bytes

    // Service start types (same numbers as the registry "Start" value).
    enum : uint32_t { START_BOOT = 0, START_SYSTEM = 1, START_AUTO = 2, START_MANUAL = 3, START_DISABLED = 4 };

    enum class Op : uint8_t
    {
        RegSet,          // hive, key, name ("" = default value), type, num / str (MultiSz: entries joined with '\n')
        RegDel,          // delete one value (absent = already satisfied)
        RegDelKey,       // delete a whole key tree (absent = already satisfied)
        SvcStart,        // name -> start type (num); stop = also stop it now
        SvcDelete,       // delete the service (one-way)
        TaskEnable,      // key = task path, e.g. "Microsoft\\Windows\\Maps\\MapsUpdateTask"
        TaskDisable,
        TaskDelete,      // XML is backed up first
        AppxRemove,      // key = package name, e.g. "Microsoft.BingNews"; all users + deprovisioned
        Cmd,             // key = program, str = arguments, desc = what it does. Not observable by itself.
        PowerShell,      // str = script, desc = what it does. Not observable by itself.
        CreatePerformancePlan, // add XO's copy of Windows High performance
        // Probe-only ops (valid only in Tweak::detect)
        ProbeWof,        // key = file path: satisfied when the file is WOF-compressed (CompactOS / compact /exe)
        ProbeFileAbsent, // key = file path: satisfied when the file does not exist
        ProbeHibernate,  // satisfied when hibernation is off (num 0) / on (num 1)
    };

    struct Action
    {
        Op          op = Op::RegSet;
        Hive        hive = Hive::HKLM;
        RegType     type = RegType::Dword;
        bool        stop = false;
        uint64_t    num = 0;
        std::string key;    // registry key / service name / task path / package name / program / file path
        std::string name;   // registry value name
        std::string str;    // string data / arguments / script
        std::string desc;   // human description for Cmd / PowerShell
        int         blockCode = 0;  // Cmd/PowerShell: this non-zero exit means Windows refused (e.g. Edge's 93), reported as "blocked by Windows" not failed
    };

    enum class Category : uint8_t
    {
        Privacy,      // telemetry, diagnostics, advertising, content delivery
        AI,           // Copilot, Recall, Click to Do, AI features in inbox apps
        Services,     // service start types / removals
        Tasks,        // scheduled tasks
        Performance,  // responsiveness, gaming, background work
        Interface,    // taskbar, Start, visuals, notifications
        Explorer,     // File Explorer behaviour and layout
        ContextMenu,  // right-click menu additions / classic menu
        Apps,         // inbox app removal, Edge, Store, OneDrive
        Security,     // Defender, SmartScreen, UAC, firewall
        Updates,      // Windows Update behaviour
        System,       // power, storage, compression, hibernation, misc system
        Count
    };

    enum class Tier : uint8_t
    {
        Recommended,  // safe for everyone, fully reversible
        Aggressive,   // turns off a feature some people use; reversible
        Destructive,  // lowers security or is one-way (deletes something)
    };

    enum class Source : uint8_t
    {
        XLiteImage,    // found in the X-Lite Optimum 11 25H2 image (offline hives / file diff)
        XLiteSetup,    // SetupComplete.cmd first-boot script
        XLiteToolkit,  // the PhoenixOS toolkit shipped on the image (C:\ProgramData\PhoenixOS)
        Microsoft,     // documented Microsoft policy / CSP / setting
        Community,     // widely used, undocumented but well known setting
    };

    // Preset membership bits. "X-Lite parity" is computed from Source, not stored.
    enum : uint32_t
    {
        P_ESSENTIALS  = 1u << 0,  // safe privacy + cleanup defaults
        P_PRIVACY     = 1u << 1,  // maximum privacy (includes AI off)
        P_PERFORMANCE = 1u << 2,  // responsiveness / gaming
        P_LOOK        = 1u << 3,  // X-Lite desktop look (taskbar, Explorer, menus)
    };

    // Behaviour flags.
    enum : uint32_t
    {
        F_REBOOT         = 1u << 0,  // needs a restart to take full effect
        F_EXPLORER       = 1u << 1,  // takes effect after Explorer restarts
        F_SIGNOUT        = 1u << 2,  // needs sign-out
        F_TOOLKIT        = 1u << 3,  // two-way switch shown in the Toolkit view (both states are useful)
        F_REVERT_DELETES = 1u << 4,  // revert = delete every RegSet value in apply (typical for policies)
        F_SLOW           = 1u << 5,  // long-running (minutes); shows progress
        F_WIN11          = 1u << 6,  // Windows 11 only (build >= 22000)
        F_APP_PICK       = 1u << 7,  // individual debloat option, only staged by direct selection
    };

    // Field order matters for C++20 designated initializers: keep catalog files in this order.
    struct Tweak
    {
        std::string id;        // stable kebab-case id, unique
        std::string name;      // short imperative title, e.g. "Turn off telemetry"
        std::string summary;   // one line shown under the title
        std::string details;   // longer explanation: what changes, what you lose, where it came from
        std::string warning;   // shown in amber when non-empty
        Category    cat = Category::Privacy;
        Tier        tier = Tier::Recommended;
        Source      src = Source::Microsoft;
        uint32_t    presets = 0;
        uint32_t    flags = 0;
        uint32_t    minBuild = 0;          // 0 = any; 22000 = Windows 11; 26100 = 24H2; 26200 = 25H2
        uint32_t    maxBuild = 0;          // inclusive; 0 = no upper limit
        std::vector<Action> apply;
        std::vector<Action> revert;        // empty + no F_REVERT_DELETES = one-way
        std::vector<Action> detect;        // empty = detect from apply
    };

    enum class State : uint8_t
    {
        Unknown,        // not scanned yet / nothing observable
        Applied,
        NotApplied,
        Partial,
        NotPresent,     // everything it removes is already absent (nothing to do)
        NotApplicable,  // wrong Windows build
    };

    inline bool OneWay(const Tweak& t) { return t.revert.empty() && !(t.flags & F_REVERT_DELETES); }

    inline bool SupportsBuild(const Tweak& t, uint32_t build)
    {
        return build >= t.minBuild && (!t.maxBuild || build <= t.maxBuild)
            && (!(t.flags & F_WIN11) || build >= 22000);
    }
}
