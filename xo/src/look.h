// XO — "Set up the X-Lite look": verifies, installs and configures selected desktop tools.
//
// Rules: nothing downloads without the user's consent; every file is verified against a pinned SHA-256
// before anything runs; only tools XO installed are ever removed; shell-side steps run unelevated.
// Spec and sources: docs/LOOK-TOOLS.md.
#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace xo { class Engine; }

namespace xo::look
{
    enum class Comp : uint8_t { Everything, OpenShell, BlurMica, StartAllBack, ExplorerToolbar, ExplorerMica, Count };

    constexpr bool UsesWindhawk(Comp c) { return c == Comp::ExplorerToolbar || c == Comp::ExplorerMica; }

    struct Package
    {
        Comp        comp;
        const char* id;          // "everything"
        const char* name;        // "Everything"
        const char* role;        // "Instant file search (replaces X-Lite's Search.exe)"
        const char* version;
        const char* publisher;
        const char* license;
        const char* homepage;
        const char* url;         // pinned download
        const char* sha256;      // lowercase hex of the download
        uint64_t    size;        // bytes (informational)
        const char* credit;      // shown in the consent dialog
    };
    const Package& Pkg(Comp c);
    bool DefaultSelected(Comp c);
    void SetSandbox(bool on);           // demo / tests: simulate under HKCU\Software\XO-Demo\Look

    enum class Status : uint8_t { NotInstalled, Installed, Configured, Foreign, Conflict, Unsupported };
    struct CompState
    {
        Status      status = Status::NotInstalled;
        bool        byXO = false;        // XO's manifest says XO installed it
        std::string detail;              // version found, conflict name...
    };
    CompState Detect(Comp c);
    const char* StatusLabel(Status s);

    using Progress = std::function<void(float, const std::string&)>;
    using LogFn = std::function<void(const std::string&)>;

    struct Options
    {
        bool comps[(int)Comp::Count] = { true, true, true, true, true, true };
        bool sandbox = false;            // simulate every step (no network, no installs)
        bool restartExplorer = false;    // the caller also changed native shell settings
        std::atomic<bool>* cancel = nullptr;
        Progress progress;
        LogFn log;
    };

    struct Result
    {
        bool ok = false;
        std::vector<std::pair<std::string, std::string>> perTool;    // name, "ok" / error
    };

    // Elevated. Downloads + verifies everything first, then installs, configures, restarts Explorer once.
    Result Install(const Options& o);
    // Elevated. Removes only what XO's manifest lists, in reverse order.
    Result Remove(const Options& o);

    enum class Pointer : uint8_t { Keep, WindowsDefault, DarkElegant, DarkCrystal };
    struct Appearance
    {
        bool wallpaper = false;
        Pointer pointer = Pointer::Keep;
    };
    struct AppearanceAssets
    {
        std::wstring wallpaper;
        bool darkElegant = false, darkCrystal = false;
    };
    AppearanceAssets FindAppearanceAssets();
    Appearance ReadAppearance(Engine& engine);
    Result ApplyAppearance(const Appearance& selection, Engine& engine, const std::wstring& journalDir);

    // Building blocks (also unit-tested)
    std::string Sha256File(const std::wstring& file);
    bool Download(const std::string& url, const std::wstring& file, const std::atomic<bool>* cancel,
                  const std::function<void(uint64_t, uint64_t)>& progress, std::string& err);
    std::wstring Dir();                  // %ProgramData%\XO\Look (admin-only ACL via ProgramDataDir)
    std::string OpenShellXml(bool fluentMetro = true);  // true: Fluent-Metro skin; false: built-in Immersive fallback
    std::string BlurMicaIni();
}
