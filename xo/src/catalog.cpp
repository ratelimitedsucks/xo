#include "catalog.h"
#include "catalog_dsl.h"
#include "util.h"
#include <map>
#include <set>

namespace xo
{
    static const CategoryInfo kCats[] = {
        { Category::Privacy,     "Privacy",          "Telemetry, diagnostics, advertising and suggested content." },
        { Category::AI,          "AI & Copilot",     "Copilot, Recall, Click to Do and the AI features built into Windows apps." },
        { Category::Services,    "Services",         "Background services that collect data or that most PCs never use." },
        { Category::Tasks,       "Scheduled tasks",  "Maintenance and telemetry jobs Windows runs on a timer." },
        { Category::Performance, "Performance",      "Responsiveness, gaming and background work." },
        { Category::Interface,   "Interface",        "Taskbar, Start, visual effects and notifications." },
        { Category::Explorer,    "File Explorer",    "How Explorer opens, what it shows and how it looks." },
        { Category::ContextMenu, "Context menus",    "Right-click menu entries and the classic menu." },
        { Category::Apps,        "Apps",             "Inbox apps, Edge, OneDrive and Store behaviour." },
        { Category::Security,    "Security",         "Defender, SmartScreen, UAC and the firewall. Change with care." },
        { Category::Updates,     "Updates",          "When and how Windows Update installs and restarts." },
        { Category::System,      "System",           "Power, storage, compression and other system-wide settings." },
    };
    static_assert(sizeof(kCats) / sizeof(kCats[0]) == (size_t)Category::Count, "category table out of sync");

    const CategoryInfo& CatInfo(Category c) { return kCats[(size_t)c < (size_t)Category::Count ? (size_t)c : 0]; }

    const char* TierLabel(Tier t)
    {
        switch (t)
        {
        case Tier::Recommended: return "Recommended";
        case Tier::Aggressive:  return "Aggressive";
        case Tier::Destructive: return "Destructive";
        }
        return "";
    }

    const char* SourceLabel(Source s)
    {
        switch (s)
        {
        case Source::XLiteImage:   return "X-Lite image";
        case Source::XLiteSetup:   return "X-Lite first-boot script";
        case Source::XLiteToolkit: return "X-Lite toolkit";
        case Source::Microsoft:    return "Microsoft documented";
        case Source::Community:    return "Community";
        }
        return "";
    }

    const char* SourceShort(Source s)
    {
        switch (s)
        {
        case Source::XLiteImage:
        case Source::XLiteSetup:   return "X-LITE";
        case Source::XLiteToolkit: return "TOOLKIT";
        case Source::Microsoft:    return "MICROSOFT";
        case Source::Community:    return "COMMUNITY";
        }
        return "";
    }

    const char* StateLabel(State s)
    {
        switch (s)
        {
        case State::Unknown:       return "Unknown";
        case State::Applied:       return "Applied";
        case State::NotApplied:    return "Not applied";
        case State::Partial:       return "Partial";
        case State::NotPresent:    return "Nothing to remove";
        case State::NotApplicable: return "Not for this Windows";
        }
        return "";
    }

    const PresetInfo kPresets[] = {
        { "essentials",  "Essentials",    "Safe privacy and cleanup defaults for any PC.", P_ESSENTIALS },
        { "privacy",     "Privacy",       "Everything that stops data leaving the PC, AI features included.", P_PRIVACY },
        { "performance", "Performance",   "Less background work, snappier desktop, better for games.", P_PERFORMANCE },
        { "xlite-look",  "X-Lite look",   "Built-in Windows look tweaks. Set up the classic Start menu in Appearance.", P_LOOK },
        { "xlite-full",  "X-Lite parity", "Everything the X-Lite image does, risky changes included.", 0 },
    };
    const int kPresetCount = (int)(sizeof(kPresets) / sizeof(kPresets[0]));

    bool InPreset(const Tweak& t, const PresetInfo& p)
    {
        if (t.flags & F_APP_PICK) return false;
        if (p.bit) return (t.presets & p.bit) != 0;
        return t.src == Source::XLiteImage || t.src == Source::XLiteSetup;
    }

    const PresetInfo* FindPreset(const std::string& id)
    {
        for (int i = 0; i < kPresetCount; i++)
            if (Lower(id) == kPresets[i].id) return &kPresets[i];
        return nullptr;
    }

    static void AddAppPicks(std::vector<Tweak>& catalog)
    {
        struct AppPick { const char* id; const char* label; const char* package; const char* purpose; uint32_t minBuild = 0; };
        static constexpr AppPick apps[] = {
            { "calculator", "Calculator", "Microsoft.WindowsCalculator", "Built-in calculator." },
            { "camera", "Camera", "Microsoft.WindowsCamera", "Windows camera capture app." },
            { "clipchamp", "Clipchamp", "Clipchamp.Clipchamp", "Microsoft's video editor." },
            { "clock", "Clock", "Microsoft.WindowsAlarms", "Alarms, timers and focus sessions." },
            { "feedback-hub", "Feedback Hub", "Microsoft.WindowsFeedbackHub", "Windows feedback and diagnostic reporting app." },
            { "get-help", "Get Help", "Microsoft.GetHelp", "Windows help and guided troubleshooting." },
            { "media-player", "Media Player", "Microsoft.ZuneMusic", "Media Player on Windows 11 or Groove Music on older installations." },
            { "microsoft-365", "Microsoft 365 Hub", "Microsoft.MicrosoftOfficeHub", "Microsoft 365 launcher. Installed desktop Office apps use separate packages." },
            { "news", "Microsoft News", "Microsoft.BingNews", "Standalone Microsoft news app." },
            { "notepad", "Notepad", "Microsoft.WindowsNotepad", "Store version of Notepad. File associations may need to be reset." },
            { "outlook", "New Outlook", "Microsoft.OutlookForWindows", "New Outlook mail app. Check for local data before removing it." },
            { "paint", "Paint", "Microsoft.Paint", "Store version of Paint." },
            { "phone-link", "Phone Link", "Microsoft.YourPhone", "Phone pairing, calls and notifications from your phone." },
            { "photos", "Photos", "Microsoft.Windows.Photos", "Windows photo viewer. Set another default photo app if needed." },
            { "power-automate", "Power Automate", "Microsoft.PowerAutomateDesktop", "Microsoft desktop automation app." },
            { "quick-assist", "Quick Assist", "MicrosoftCorporationII.QuickAssist", "Microsoft remote support app." },
            { "snipping-tool", "Snipping Tool", "Microsoft.ScreenSketch", "Snipping Tool or Snip & Sketch. Win+Shift+S may stop working." },
            { "solitaire", "Solitaire Collection", "Microsoft.MicrosoftSolitaireCollection", "Microsoft's Solitaire games." },
            { "sound-recorder", "Sound Recorder", "Microsoft.WindowsSoundRecorder", "Built-in audio recording app." },
            { "sticky-notes", "Sticky Notes", "Microsoft.MicrosoftStickyNotes", "Sticky Notes. Back up unsynced notes first." },
            { "teams", "Microsoft Teams (Store)", "MSTeams", "Removes the MSTeams package when installed." },
            { "terminal", "Windows Terminal", "Microsoft.WindowsTerminal", "Terminal app. Command Prompt and PowerShell are separate." },
            { "todo", "Microsoft To Do", "Microsoft.Todos", "Microsoft task and list app." },
            { "weather", "Microsoft Weather", "Microsoft.BingWeather", "Standalone weather app." },
            { "widgets", "Windows 11 Widgets", "MicrosoftWindows.Client.WebExperience", "Removes Windows Web Experience Pack and its Widgets board.", 22000 },
            { "xbox", "Xbox app", "Microsoft.GamingApp", "Xbox app used for Game Pass and the game library." },
            { "xbox-console", "Xbox Console Companion", "Microsoft.XboxApp", "Legacy Xbox companion app found on some Windows 10 installations." },
            { "xbox-game-bar", "Xbox Game Bar", "Microsoft.XboxGamingOverlay", "Game Bar overlays, shortcuts and capture." },
        };
        for (const AppPick& app : apps)
        {
            catalog.push_back({
                .id = std::string("debloat-") + app.id,
                .name = std::string("Remove ") + app.label,
                .summary = app.purpose,
                .details = std::string("Removes ") + app.package + " for all users and deprovisions it for new profiles.",
                .warning = "Removal is one-way in XO. App data may be lost. Reinstall from the Store or winget if available.",
                .cat = Category::Apps, .tier = Tier::Destructive, .src = Source::Community,
                .flags = F_APP_PICK, .minBuild = app.minBuild,
                .apply = { dsl::appx(app.package) },
            });
        }
    }

    std::vector<Tweak> BuildCatalog()
    {
        std::vector<Tweak> c;
        c.reserve(256);
        add_xlite(c);
        add_extras(c);
        AddAppPicks(c);
        return c;
    }

    // ------------------------------------------------------------------------------------------
    static bool IsProbe(Op op) { return op == Op::ProbeWof || op == Op::ProbeFileAbsent || op == Op::ProbeHibernate; }
    static bool Observable(Op op) { return op != Op::Cmd && op != Op::PowerShell; }

    std::vector<std::string> ValidateCatalog(const std::vector<Tweak>& c)
    {
        std::vector<std::string> p;
        std::set<std::string> ids;
        // hive|key|name -> (tweak id, value text) for RegSet targets
        std::map<std::string, std::pair<std::string, std::string>> regTargets;

        for (const Tweak& t : c)
        {
            const std::string who = "[" + t.id + "] ";
            if (t.id.empty()) p.push_back("tweak with empty id: " + t.name);
            if (!ids.insert(t.id).second) p.push_back(who + "duplicate id");
            for (char ch : t.id)
                if (!((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-')) { p.push_back(who + "id is not kebab-case"); break; }
            if (t.name.empty() || t.summary.empty() || t.details.empty()) p.push_back(who + "missing name, summary or details");
            if (t.name.size() > 44) p.push_back(who + "name longer than 44 characters");
            if (t.summary.size() > 110) p.push_back(who + "summary longer than 110 characters");
            if ((size_t)t.cat >= (size_t)Category::Count) p.push_back(who + "bad category");
            if (t.apply.empty()) p.push_back(who + "empty apply list");
            const uint32_t firstBuild = (t.flags & F_WIN11) && t.minBuild < 22000 ? 22000 : t.minBuild;
            if (t.maxBuild && t.maxBuild < firstBuild) p.push_back(who + "empty Windows build range");

            const bool oneWay = OneWay(t);
            if (oneWay && t.tier == Tier::Recommended) p.push_back(who + "one-way tweak marked Recommended");
            if (t.tier == Tier::Destructive && t.presets) p.push_back(who + "Destructive tweak is in a preset");
            if ((t.flags & F_TOOLKIT) && oneWay) p.push_back(who + "toolkit switch without a revert");
            if ((t.flags & F_REVERT_DELETES) && !t.revert.empty()) p.push_back(who + "F_REVERT_DELETES with an explicit revert list");
            if (t.flags & F_REVERT_DELETES)
            {
                bool anyReg = false;
                for (const Action& a : t.apply) anyReg |= a.op == Op::RegSet;
                if (!anyReg) p.push_back(who + "F_REVERT_DELETES but no registry value to delete");
            }

            bool observable = false;
            const auto& det = t.detect.empty() ? t.apply : t.detect;
            for (const Action& a : det) observable |= Observable(a.op);
            if (!observable) p.push_back(who + "nothing observable (needs .detect)");

            auto checkList = [&](const std::vector<Action>& list, const char* what, bool probesAllowed) {
                for (const Action& a : list)
                {
                    if (IsProbe(a.op) && !probesAllowed) p.push_back(who + what + ": probe op outside .detect");
                    switch (a.op)
                    {
                    case Op::RegSet: case Op::RegDel: case Op::RegDelKey:
                        if (a.key.empty()) p.push_back(who + what + ": empty registry key");
                        if (StartsWithI(a.key, "HKEY") || StartsWithI(a.key, "HKLM") || StartsWithI(a.key, "HKCU") || (!a.key.empty() && a.key[0] == '\\'))
                            p.push_back(who + what + ": registry key must be relative to the hive: " + a.key);
                        if (!a.key.empty() && a.key.back() == '\\') p.push_back(who + what + ": trailing backslash: " + a.key);
                        break;
                    case Op::SvcStart:
                        if (a.num > 4) p.push_back(who + what + ": bad service start type for " + a.key);
                        [[fallthrough]];
                    case Op::SvcDelete:
                        if (a.key.empty() || a.key.find('\\') != std::string::npos) p.push_back(who + what + ": bad service name " + a.key);
                        break;
                    case Op::TaskEnable: case Op::TaskDisable: case Op::TaskDelete:
                        if (a.key.empty() || a.key[0] == '\\') p.push_back(who + what + ": task path must not start with a backslash: " + a.key);
                        break;
                    case Op::AppxRemove:
                        if (a.key.empty() || a.key.find(' ') != std::string::npos) p.push_back(who + what + ": bad package name " + a.key);
                        break;
                    case Op::Cmd:
                        if (a.key.empty() || a.desc.empty()) p.push_back(who + what + ": command without program or description");
                        break;
                    case Op::PowerShell:
                        if (a.str.empty() || a.desc.empty()) p.push_back(who + what + ": PowerShell without script or description");
                        break;
                    default: break;
                    }
                }
            };
            checkList(t.apply, "apply", false);
            checkList(t.revert, "revert", false);
            checkList(t.detect, "detect", true);

            for (const Action& a : t.apply)
            {
                if (a.op != Op::RegSet) continue;
                std::string k = Lower(std::string(a.hive == Hive::HKLM ? "HKLM\\" : "HKCU\\") + a.key + "|" + a.name);
                std::string v = std::to_string((int)a.type) + ":" + std::to_string(a.num) + ":" + a.str;
                auto it = regTargets.find(k);
                if (it == regTargets.end()) regTargets[k] = { t.id, v };
                else if (it->second.first != t.id)
                    p.push_back(who + "sets the same registry value as [" + it->second.first + "]: " + k + (it->second.second == v ? " (same data)" : " (different data)"));
            }
        }
        return p;
    }
}
