#include "look.h"
#include "catalog_dsl.h"
#include "engine.h"
#include "journal.h"
#include "sysinfo.h"
#include "util.h"

#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <algorithm>

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "bcrypt.lib")

namespace xo::look
{
    static constexpr char kWindhawkUrl[] = "https://github.com/ramensoftware/windhawk/releases/download/2.0.0-beta.1/windhawk_setup.exe";
    static constexpr char kWindhawkSha256[] = "c1b437e0a4684966aafa19a61f74994d069f72d602df273d7ebf7b6bc0fce4f4";
    static constexpr uint64_t kWindhawkSize = 18665000;

    // Pinned packages: versions and SHA-256 read from the publishers' own metadata on 2026-11-24
    // (GitHub release API digests; voidtools' .sha256 file). See docs/LOOK-TOOLS.md.
    static const Package kPkgs[] = {
        { Comp::Everything, "everything", "Everything", "Instant file search, the tool X-Lite ships as Search.exe",
          "1.4.1.1032", "voidtools", "MIT-style (voidtools License.txt)", "https://www.voidtools.com",
          "https://www.voidtools.com/Everything-1.4.1.1032.x64.en-US-Setup.exe",
          "97b057cb3211192f0c821e0a7bf602c6b6a4173f7595a22d6174c03d2b4d301f", 1800000,
          "Everything by voidtools (David Carpenter)." },
        { Comp::OpenShell, "openshell", "Open-Shell", "Modern dark Start menu, Windows 11 style (Open-Shell + Fluent-Metro skin)",
          "4.4.198", "Open-Shell project", "MIT", "https://github.com/Open-Shell/Open-Shell-Menu",
          "https://github.com/Open-Shell/Open-Shell-Menu/releases/download/v4.4.198/OpenShellSetup_4_4_198.exe",
          "a4d2d4459de55b5e962ba2a14f7bb794170511649138173dfa72949837b48c3f", 9924608,
          "Open-Shell Menu (MIT). Also fetches the Fluent-Metro skin from its author's GitHub (bonzibudd) to style the menu." },
        { Comp::BlurMica, "explorerblurmica", "ExplorerBlurMica", "Frosted (acrylic) File Explorer, with X-Lite's exact settings",
          "2.1.0", "Maplespe", "LGPL-3.0", "https://github.com/Maplespe/ExplorerBlurMica",
          "https://github.com/Maplespe/ExplorerBlurMica/releases/download/2.1.0/Release_x64.zip",
          "71f678c2356a11a18f9b1e3935d64e035c4f3db71ecf76ff3d27878694f358d5", 280822,
          "ExplorerBlurMica by Maplespe (LGPL-3.0), downloaded from the author's GitHub releases." },
        { Comp::StartAllBack, "startallback", "StartAllBack", "X-Lite's compact Start menu, Mica Explorer header and classic right-click menus",
          "3.9.29", "StartAllBack", "Commercial trial", "https://www.startallback.com/",
          "https://startisback.sfo3.cdn.digitaloceanspaces.com/StartAllBack_3.9.29_setup.exe",
          "f6ac577834e948c0145cb7bfe5744ae029106bb108d3df909097fda4f170e7b8", 2141440,
          "Official StartAllBack installer. Continued use after the trial requires a license. XO can configure an existing installation." },
        { Comp::ExplorerToolbar, "explorer-toolbar", "Classic Explorer toolbar", "Windhawk's Classic Explorer navigation bar mod puts the command bar above the address bar and keeps tabs.",
          "Windhawk 2.0 beta 1", "Ramen Software / m417z", "GPL-3.0", "https://windhawk.net/mods/explorer-frame-classic",
          kWindhawkUrl, kWindhawkSha256, kWindhawkSize,
          "Optional pre-release. Windhawk installs mod 1.0.9 from its own catalog." },
        { Comp::ExplorerMica, "explorer-mica", "Explorer toolbar Mica", "Adds wallpaper-tinted Mica, puts the command bar above the address bar, and hides the Details button.",
          "Windhawk 2.0 beta 1", "Ramen Software / m417z", "GPL-3.0", "https://windhawk.net/mods/windows-11-file-explorer-styler",
          kWindhawkUrl, kWindhawkSha256, kWindhawkSize,
          "Optional pre-release. Windhawk installs File Explorer Styler 1.7.1 from its catalog." },
    };

    const Package& Pkg(Comp c) { return kPkgs[(int)c]; }
    bool DefaultSelected(Comp c)
    {
        return c == Comp::Everything || (Sys().build >= 22000 ? c == Comp::StartAllBack : c == Comp::OpenShell);
    }

    // Fluent-Metro Open-Shell skin (bonzibudd) — the modern, dark, Windows 11-style Start menu skin.
    // It is published with no license file, so XO never bundles/redistributes it: it downloads the user's
    // own copy from the author's GitHub release at install time and verifies it against this pinned SHA-256
    // (release v1.5.3, read 2026-11-24). If the download or copy fails, the menu falls back to the built-in
    // Immersive dark skin so Open-Shell still works. See docs/LOOK-TOOLS.md §2.3.
    static const char* kSkinUrl    = "https://github.com/bonzibudd/Fluent-Metro/releases/download/v1.5.3/Fluent-Metro_1.5.3.zip";
    static const char* kSkinSha256 = "7d50f7deac9af1c60640d7b40a7bc9b7e68ade421237a293958c4bcb03f6b868";
    static const char* kSkinZip    = "Fluent-Metro_1.5.3.zip";

    const char* StatusLabel(Status s)
    {
        switch (s)
        {
        case Status::NotInstalled: return "Not installed";
        case Status::Installed:    return "Installed";
        case Status::Configured:   return "Installed and set up";
        case Status::Foreign:      return "Installed (not by XO)";
        case Status::Conflict:     return "Conflict";
        case Status::Unsupported:  return "Not for this Windows";
        }
        return "";
    }

    static const wchar_t* kBlurClsid = L"{887D3A6A-502E-4AF5-9CE6-D515E12AFE89}";
    static bool g_sandbox = false;
    void SetSandbox(bool on) { g_sandbox = on; }

    std::wstring Dir()
    {
        std::wstring d = g_sandbox ? AppDataDir() + L"\\SandboxLook" : ProgramDataDir() + L"\\Look";
        EnsureDir(d);
        return d;
    }

    static std::wstring ProgramFiles()
    {
        wchar_t* p = nullptr;
        std::wstring s = L"C:\\Program Files";
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_ProgramFiles, 0, nullptr, &p)) && p) { s = p; CoTaskMemFree(p); }
        return s;
    }
    static std::wstring BlurDir() { return ProgramFiles() + L"\\XO\\Look\\ExplorerBlurMica"; }

    // ---- registry helpers ------------------------------------------------------------------------
    static std::wstring RegStr(HKEY root, const std::wstring& key, const wchar_t* name)
    {
        wchar_t buf[2048]; DWORD sz = sizeof(buf), type = 0;
        if (RegGetValueW(root, key.c_str(), name, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_SUBKEY_WOW6464KEY, &type, buf, &sz) != ERROR_SUCCESS) return {};
        return buf;
    }
    static bool KeyExists(HKEY root, const std::wstring& key)
    {
        HKEY k = nullptr;
        if (RegOpenKeyExW(root, key.c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &k) != ERROR_SUCCESS) return false;
        RegCloseKey(k);
        return true;
    }
    static const wchar_t* kStartAllBackKey = L"Software\\StartIsBack";
    static bool HasStartAllBack()
    {
        const wchar_t* uninstall = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\StartAllBack";
        return KeyExists(HKEY_LOCAL_MACHINE, uninstall) || KeyExists(HKEY_CURRENT_USER, uninstall);
    }

    static const wchar_t* WindhawkModId(Comp c)
    {
        return c == Comp::ExplorerMica ? L"windows-11-file-explorer-styler" : L"explorer-frame-classic";
    }
    static std::wstring WindhawkModKey(const wchar_t* id)
    {
        return std::wstring(L"SOFTWARE\\Windhawk\\Engine\\Mods\\") + id;
    }
    static const wchar_t* kWindhawkUninstall = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Windhawk";

    static std::wstring WindhawkCli()
    {
        std::wstring dir = RegStr(HKEY_LOCAL_MACHINE, kWindhawkUninstall, L"InstallLocation");
        if (dir.empty()) dir = ProgramFiles() + L"\\Windhawk";
        const std::wstring cli = dir + L"\\windhawk-cli.exe";
        return FileExists(cli) ? cli : std::wstring{};
    }

    static bool HasWindhawk()
    {
        return KeyExists(HKEY_LOCAL_MACHINE, kWindhawkUninstall) ||
               KeyExists(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Windhawk") ||
               FileExists(ProgramFiles() + L"\\Windhawk\\windhawk.exe");
    }

    static bool WindhawkModEnabled(const std::wstring& key)
    {
        DWORD disabled = 1, size = sizeof(disabled);
        return RegGetValueW(HKEY_LOCAL_MACHINE, key.c_str(), L"Disabled",
                            RRF_RT_REG_DWORD | RRF_SUBKEY_WOW6464KEY, nullptr, &disabled, &size) == ERROR_SUCCESS &&
               !disabled;
    }

    struct WindhawkSetting { const wchar_t* name; const wchar_t* value; };
    static constexpr WindhawkSetting kExplorerMicaSettings[] = {
        { L"backgroundTranslucentEffect", L"mica" },
        { L"backgroundTranslucentEffectRegion", L"explorerFrame" },
        { L"controlStyles[0].target", L"FileExplorerExtensions.CommandBarControl > Grid, FileExplorerExtensions.CommandBarControl_Wave1 > Grid, Grid#CommandBarControlRootGrid" },
        { L"controlStyles[0].styles[0]", L"Background=Transparent" },
        { L"controlStyles[1].target", L"CommandBar#FileExplorerCommandBar" },
        { L"controlStyles[1].styles[0]", L"Background=Transparent" },
        { L"controlStyles[2].target", L"Grid#NavigationBarControlGrid, FileExplorerExtensions.NavigationBarControl > Grid" },
        { L"controlStyles[2].styles[0]", L"Background=Transparent" },
        { L"controlStyles[3].target", L"CommandBar#FileExplorerSecondaryCommandBar" },
        { L"controlStyles[3].styles[0]", L"Visibility=Collapsed" },
        { L"controlStyles[4].target", L"FileExplorerExtensions.NavigationBarControl" },
        { L"controlStyles[4].styles[0]", L"Grid.Row=2" },
        { L"controlStyles[5].target", L"FileExplorerExtensions.CommandBarControl_Wave1, FileExplorerExtensions.CommandBarControl" },
        { L"controlStyles[5].styles[0]", L"Grid.Row=1" },
        { L"controlStyles[6].target", L"Grid#NormalModeGrid, AutoSuggestBox#FileExplorerSearchBox > Grid#LayoutRoot > TextBox > Grid@CommonStates > Border#BorderElement" },
        { L"controlStyles[6].styles[0]", LR"(Background:=<SolidColorBrush Color="{ThemeResource SystemChromeLowColor}" />)" },
        { L"controlStyles[6].styles[1]", L"BorderBrush=#606060" },
        { L"controlStyles[6].styles[2]", L"BorderThickness=1" },
        { L"controlStyles[6].styles[3]", L"CornerRadius=4" },
        { L"controlStyles[6].styles[4]", L"Height=28" },
        { L"controlStyles[6].styles[5]", L"MinHeight=28" },
        { L"controlStyles[6].styles[6]", L"VerticalAlignment=Center" },
        { L"controlStyles[7].target", L"AutoSuggestBox#PART_AutoSuggestBox > Grid#LayoutRoot > TextBox#TextBox" },
        { L"controlStyles[7].styles[0]", L"CornerRadius=4" },
        { L"controlStyles[8].target", L"AutoSuggestBox#FileExplorerSearchBox" },
        { L"controlStyles[8].styles[0]", L"MinWidth=112" },
        { L"controlStyles[8].styles[1]", L"Width=164" },
        { L"controlStyles[8].styles[2]", L"HorizontalAlignment=Left" },
        { L"controlStyles[8].styles[3]", L"Margin=8,0,0,0" },
        { L"controlStyles[9].target", L"Grid#NavigationBarControlGrid" },
        { L"controlStyles[9].styles[0]", LR"(ColumnDefinitions:=<ColumnDefinitionCollection><ColumnDefinition Width="Auto"/><ColumnDefinition Width="69*"/><ColumnDefinition Width="31*"/></ColumnDefinitionCollection>)" },
        { L"controlStyles[10].target", L"AutoSuggestBox#FileExplorerSearchBox > Grid#LayoutRoot > TextBox#TextBox" },
        { L"controlStyles[10].styles[0]", L"FontSize=12" },
    };

    static bool WindhawkModConfigured(Comp c, const std::wstring& key)
    {
        if (!WindhawkModEnabled(key)) return false;
        const auto settings = key + L"\\Settings";
        if (c == Comp::ExplorerToolbar)
            return RegStr(HKEY_LOCAL_MACHINE, settings, L"explorerStyle") == L"classicNavigationBar";
        return std::all_of(std::begin(kExplorerMicaSettings), std::end(kExplorerMicaSettings), [&](const auto& setting) {
            return RegStr(HKEY_LOCAL_MACHINE, settings, setting.name) == setting.value;
        });
    }

    static std::string ExplorerMicaConflict()
    {
        const auto blurRegistration = std::wstring(L"SOFTWARE\\Classes\\CLSID\\") + kBlurClsid + L"\\InprocServer32";
        if (KeyExists(HKEY_LOCAL_MACHINE, blurRegistration) || KeyExists(HKEY_CURRENT_USER, blurRegistration))
            return "ExplorerBlurMica is installed";
        if (WindhawkModEnabled(WindhawkModKey(L"windows-11-taskbar-styler")))
            return "Windows 11 Taskbar Styler is enabled";
        return {};
    }

    // The 22621.1992 Admin hive supplies the menu layout. The reference VM confirms the Explorer
    // switches that the old StartAllBack build left at defaults.
    struct StartSetting { const char* name; DWORD value; };
    static constexpr StartSetting kStartSettings[] = {
        { "FrameStyle", 0 }, { "StartMenuDefaultView", 1 }, { "Start_LargeAllAppsIcons", 0 },
        { "AllProgramsFlyout", 0 }, { "StartMetroAppsFolder", 1 }, { "Start_SortOverride", 10 },
        { "Start_NotifyNewApps", 0 }, { "Start_AutoCascade", 0 }, { "HideUserFrame", 1 },
        { "Start_RightPaneIcons", 2 }, { "Start_MinMFU", 9 }, { "Start_ShowUser", 1 },
        { "Start_ShowMyDocs", 1 }, { "Start_ShowMyPics", 1 }, { "Start_ShowMyMusic", 1 },
        { "Start_ShowDownloads", 1 }, { "Start_ShowMyComputer", 1 }, { "Start_ShowControlPanel", 1 },
        { "Start_ShowPCSettings", 1 }, { "Start_ShowRun", 1 }, { "Start_ShowRecentDocs", 0 },
        { "Start_ShowVideos", 0 }, { "Start_ShowSkyDrive", 0 }, { "StartMenuFavorites", 0 },
        { "Start_ShowNetPlaces", 0 }, { "Start_ShowNetConn", 0 }, { "Start_AdminToolsRoot", 0 },
        { "Start_ShowPrinters", 0 }, { "Start_ShowSetProgramAccessAndDefaults", 0 },
        { "Start_ShowTerminal", 0 }, { "Start_ShowCommandPrompt", 0 },
        { "NavBarGlass", 1 }, { "OldSearch", 1 }, { "RestyleIcons", 1 }, { "NoXAMLMenus", 1 },
        { "BottomDetails", 0 }, { "UndeadControlPanel", 1 }, { "RestyleControls", 1 },
    };
    static bool StartSettingMatches(const StartSetting& setting)
    {
        DWORD value = 0, size = sizeof(value);
        return RegGetValueW(HKEY_CURRENT_USER, kStartAllBackKey, W(setting.name).c_str(),
                            RRF_RT_REG_DWORD, nullptr, &value, &size) == ERROR_SUCCESS && value == setting.value;
    }
    // Uninstall entry whose DisplayName starts with `prefix` -> key name (product code) and uninstall string
    static bool FindUninstall(const std::wstring& prefix, std::wstring& keyName, std::wstring& uninstall)
    {
        for (REGSAM view : { KEY_WOW64_64KEY, KEY_WOW64_32KEY })
        {
            HKEY root = nullptr;
            if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall", 0, KEY_READ | view, &root) != ERROR_SUCCESS) continue;
            for (DWORD i = 0;; i++)
            {
                wchar_t name[256]; DWORD n = 256;
                if (RegEnumKeyExW(root, i, name, &n, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
                wchar_t dn[512]; DWORD sz = sizeof(dn);
                if (RegGetValueW(root, name, L"DisplayName", RRF_RT_REG_SZ, nullptr, dn, &sz) != ERROR_SUCCESS) continue;
                if (_wcsnicmp(dn, prefix.c_str(), prefix.size()) != 0) continue;
                keyName = name;
                wchar_t us[2048]; sz = sizeof(us);
                uninstall = RegGetValueW(root, name, L"UninstallString", RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, nullptr, us, &sz) == ERROR_SUCCESS ? us : L"";
                RegCloseKey(root);
                return true;
            }
            RegCloseKey(root);
        }
        return false;
    }

    // ---- manifest: what XO installed ---------------------------------------------------------------
    static std::wstring ManifestPath() { return Dir() + L"\\installed.txt"; }
    static bool ByXO(Comp c)
    {
        std::vector<uint8_t> b;
        if (!ReadFileBytes(ManifestPath(), b)) return false;
        std::string t(b.begin(), b.end());
        for (const std::string& l : Split(t, '\n')) if (Trim(l) == Pkg(c).id) return true;
        return false;
    }
    static void SetByXO(Comp c, bool on)
    {
        std::vector<uint8_t> b;
        ReadFileBytes(ManifestPath(), b);
        std::string t(b.begin(), b.end()), out;
        for (const std::string& l : Split(t, '\n')) if (!Trim(l).empty() && Trim(l) != Pkg(c).id) out += Trim(l) + "\n";
        if (on) out += std::string(Pkg(c).id) + "\n";
        WriteFileText(ManifestPath(), out);
    }

    // ---- sandbox state -------------------------------------------------------------------------------
    static const wchar_t* kSandKey = L"Software\\XO-Demo\\Look";
    static void SandSet(Comp c, DWORD v)
    {
        HKEY k = nullptr;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, kSandKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) == ERROR_SUCCESS)
        {
            std::wstring n = W(Pkg(c).id);
            if (v) RegSetValueExW(k, n.c_str(), 0, REG_DWORD, (const BYTE*)&v, sizeof(v));
            else RegDeleteValueW(k, n.c_str());
            RegCloseKey(k);
        }
    }
    static DWORD SandGet(Comp c)
    {
        DWORD v = 0, sz = sizeof(v);
        RegGetValueW(HKEY_CURRENT_USER, kSandKey, W(Pkg(c).id).c_str(), RRF_RT_REG_DWORD, nullptr, &v, &sz);
        return v;
    }

    // ---- detection -----------------------------------------------------------------------------------
    static std::string ConflictingShell()
    {
        std::wstring k, u;
        for (const wchar_t* n : { L"StartAllBack", L"ExplorerPatcher", L"Start11", L"StartIsBack" })
            if (FindUninstall(n, k, u)) return U(n);
        if (HasStartAllBack()) return "StartAllBack";
        return {};
    }

    CompState Detect(Comp c)
    {
        CompState s;
        if (g_sandbox)
        {
            const DWORD v = SandGet(c);
            s.status = v ? Status::Configured : Status::NotInstalled;
            s.byXO = v != 0;
            return s;
        }
        s.byXO = ByXO(c);
        switch (c)
        {
        case Comp::Everything:
        {
            std::wstring k, u;
            const bool inst = FindUninstall(L"Everything", k, u) || FileExists(ProgramFiles() + L"\\Everything\\Everything.exe");
            s.status = inst ? (s.byXO ? Status::Configured : Status::Foreign) : Status::NotInstalled;
            break;
        }
        case Comp::OpenShell:
        {
            const bool inst = KeyExists(HKEY_LOCAL_MACHINE, L"Software\\OpenShell\\OpenShell");
            if (!inst)
            {
                const std::string other = ConflictingShell();
                if (!other.empty()) { s.status = Status::Conflict; s.detail = other + " is installed"; }
                break;
            }
            if (!s.byXO) { s.status = Status::Foreign; break; }
            s.status = KeyExists(HKEY_CURRENT_USER, L"Software\\OpenShell\\StartMenu\\Settings") ? Status::Configured : Status::Installed;
            break;
        }
        case Comp::BlurMica:
        {
            if (Sys().build < 22000) { s.status = Status::Unsupported; s.detail = "needs Windows 11"; break; }
            if (WindhawkModEnabled(WindhawkModKey(WindhawkModId(Comp::ExplorerMica))))
            {
                s.status = Status::Conflict;
                s.detail = "Windows 11 File Explorer Styler is enabled";
                break;
            }
            const std::wstring path = RegStr(HKEY_LOCAL_MACHINE, std::wstring(L"SOFTWARE\\Classes\\CLSID\\") + kBlurClsid + L"\\InprocServer32", nullptr);
            if (path.empty()) break;
            if (_wcsicmp(path.c_str(), (BlurDir() + L"\\ExplorerBlurMica.dll").c_str()) != 0) { s.status = Status::Foreign; s.detail = U(path); break; }
            const bool ext = KeyExists(HKEY_LOCAL_MACHINE, std::wstring(L"SOFTWARE\\Classes\\Drive\\shellex\\FolderExtensions\\") + kBlurClsid);
            std::vector<uint8_t> ini;
            const bool cfg = ReadFileBytes(BlurDir() + L"\\config.ini", ini) && std::string(ini.begin(), ini.end()) == BlurMicaIni();
            s.status = ext && cfg ? Status::Configured : Status::Installed;
            break;
        }
        case Comp::StartAllBack:
        {
            if (Sys().build < 22000) { s.status = Status::Unsupported; s.detail = "needs Windows 11"; break; }
            std::wstring key, un;
            for (const wchar_t* name : { L"Open-Shell", L"ExplorerPatcher", L"Start11", L"StartIsBack" })
                if (FindUninstall(name, key, un))
                {
                    s.status = Status::Conflict; s.detail = U(name) + " is installed"; return s;
                }
            if (HasStartAllBack())
                s.status = std::all_of(std::begin(kStartSettings), std::end(kStartSettings), StartSettingMatches)
                    ? Status::Configured : Status::Installed;
            break;
        }
        case Comp::ExplorerToolbar:
        case Comp::ExplorerMica:
        {
            const auto key = WindhawkModKey(WindhawkModId(c));
            SYSTEM_INFO system{};
            GetNativeSystemInfo(&system);
            if (Sys().build != 26100 || system.wProcessorArchitecture != PROCESSOR_ARCHITECTURE_AMD64)
            {
                s.status = Status::Unsupported;
                s.detail = "tested on Windows 11 24H2 x64";
            }
            else if (c == Comp::ExplorerMica && KeyExists(HKEY_LOCAL_MACHINE, key) && !s.byXO)
            {
                s.status = Status::Foreign;
                s.detail = "manage the existing File Explorer Styler in Windhawk";
            }
            else if (c == Comp::ExplorerMica && !(s.detail = ExplorerMicaConflict()).empty())
                s.status = Status::Conflict;
            else if (c == Comp::ExplorerMica && KeyExists(HKEY_LOCAL_MACHINE, key) &&
                     RegStr(HKEY_LOCAL_MACHINE, key, L"Version") != L"1.7.1")
            {
                s.status = Status::Conflict;
                s.detail = "this profile was tested with File Explorer Styler 1.7.1";
            }
            else if (WindhawkModConfigured(c, key))
                s.status = Status::Configured;
            else if (KeyExists(HKEY_LOCAL_MACHINE, key) && !s.byXO)
            {
                s.status = Status::Foreign;
                s.detail = "manage the existing mod in Windhawk";
            }
            else if (!WindhawkCli().empty())
                s.status = Status::Installed;
            else if (HasWindhawk())
            {
                s.status = Status::Conflict;
                s.detail = "installed Windhawk has no mod CLI";
            }
            break;
        }
        default: break;
        }
        return s;
    }

    // ---- files -------------------------------------------------------------------------------------
    std::string BlurMicaIni()
    {
        // X-Lite's exact values (image: ProgramData\PhoenixOS\Apps\Acrylic\config.ini): acrylic, dark tint, alpha 160.
        return "[config]\r\neffect=1\r\nclearAddress=true\r\nclearBarBg=true\r\nclearWinUIBg=true\r\nshowLine=false\r\n"
               "[light]\r\nr=250\r\ng=250\r\nb=250\r\na=160\r\n[dark]\r\nr=0\r\ng=0\r\nb=0\r\na=160\r\n";
    }

    std::string OpenShellXml(bool fluentMetro)
    {
        std::string x = "<?xml version=\"1.0\"?>\r\n<Settings component=\"StartMenu\" version=\"4.4.198\">\r\n"
                        "\t<MenuStyle value=\"Win7\"/>\r\n";
        if (fluentMetro)
        {
            // Fluent-Metro, tuned for a modern dark Windows 11 look: forced dark everywhere, a flat single-tone
            // background (not the two-tone split), and a border that floats off the taskbar like Win11's Start.
            x += "\t<SkinW7 value=\"Fluent-Metro\"/>\r\n\t<SkinOptionsW7>\r\n";
            for (const char* o : { "AUTOMODE_MAIN=0", "DARK_MAIN=1", "AUTOMODE_SUBMENU=0", "DARK_SUBMENU=1",
                                   "AUTOMODE_SEARCH=0", "DARK_SEARCH=1", "TWO_TONE=0", "NONE=1",
                                   "CONNECTED_BORDER=0", "FLOATING_BORDER=1", "NEW_ICONS=1", "CURVED_MENUSEL=1" })
                x += std::string("\t\t<Line>") + o + "</Line>\r\n";
            x += "\t</SkinOptionsW7>\r\n";
        }
        else
        {
            // Fallback (skin download/copy failed): Open-Shell's built-in dark Immersive skin.
            x += "\t<SkinW7 value=\"Immersive\"/>\r\n\t<SkinOptionsW7>\r\n";
            for (const char* o : { "LIGHT=0", "DARK=1", "AUTO=0", "USER_IMAGE=0", "USER_NAME=0", "CENTER_NAME=0", "SMALL_ICONS=0", "OPAQUE=0",
                                   "DISABLE_MASK=0", "BLACK_TEXT=0", "BLACK_FRAMES=0", "TRANSPARENT_LESS=0", "TRANSPARENT_MORE=1" })
                x += std::string("\t\t<Line>") + o + "</Line>\r\n";
            x += "\t</SkinOptionsW7>\r\n";
        }
        // Keep Windows 11's own Start button (don't paint Open-Shell's dated Aero flag over it).
        x += "\t<EnableStartButton value=\"0\"/>\r\n\t<CustomTaskbar value=\"0\"/>\r\n"
             "\t<RecentPrograms value=\"Frequent\"/>\r\n\t<MaxRecentPrograms value=\"9\"/>\r\n\t<AllProgramsMetro value=\"1\"/>\r\n\t<CascadeAll value=\"0\"/>\r\n"
             "\t<SearchBox value=\"Normal\"/>\r\n\t<SkipMetro value=\"1\"/>\r\n\t<MenuItems7>\r\n";
        struct It { const char* cmd; const char* set; };
        static const It items[] = {
            { "user_files", "NOEXPAND" }, { "user_documents", "NOEXPAND" }, { "user_pictures", "NOEXPAND" }, { "user_music", "NOEXPAND" },
            { "user_videos", "ITEM_DISABLED" }, { "downloads", "NOEXPAND" }, { "separator", nullptr }, { "favorites", "ITEM_DISABLED" },
            { "recent_documents", "ITEM_DISABLED" }, { "computer", "NOEXPAND" }, { "network", "ITEM_DISABLED" }, { "network_connections", "ITEM_DISABLED" },
            { "separator", nullptr }, { "pc_settings", "TRACK_RECENT" }, { "control_panel", "TRACK_RECENT" }, { "admin", "TRACK_RECENT|ITEM_DISABLED" },
            { "devices", "ITEM_DISABLED" }, { "defaults", "ITEM_DISABLED" }, { "help", "ITEM_DISABLED" }, { "run", nullptr }, { "apps", "ITEM_DISABLED" },
            { "windows_security", nullptr },
        };
        int n = 1;
        for (const It& it : items)
        {
            x += Fmt("\t\t<Line>Item%d.Command=%s</Line>\r\n", n, it.cmd);
            if (it.set) x += Fmt("\t\t<Line>Item%d.Settings=%s</Line>\r\n", n, it.set);
            n++;
        }
        x += "\t</MenuItems7>\r\n</Settings>\r\n";
        return x;
    }

    // ---- hashing / download ----------------------------------------------------------------------------
    std::string Sha256File(const std::wstring& file)
    {
        HANDLE f = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        if (f == INVALID_HANDLE_VALUE) return {};
        BCRYPT_ALG_HANDLE alg = nullptr; BCRYPT_HASH_HANDLE h = nullptr;
        std::string hex;
        if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0 && BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0) == 0)
        {
            std::vector<uint8_t> buf(1 << 16);
            DWORD got = 0;
            bool ok = true;
            while (ReadFile(f, buf.data(), (DWORD)buf.size(), &got, nullptr) && got) if (BCryptHashData(h, buf.data(), got, 0) != 0) { ok = false; break; }
            uint8_t digest[32];
            if (ok && BCryptFinishHash(h, digest, 32, 0) == 0)
            {
                static const char* hx = "0123456789abcdef";
                for (uint8_t b : digest) { hex += hx[b >> 4]; hex += hx[b & 15]; }
            }
        }
        if (h) BCryptDestroyHash(h);
        if (alg) BCryptCloseAlgorithmProvider(alg, 0);
        CloseHandle(f);
        return hex;
    }

    bool Download(const std::string& url, const std::wstring& file, const std::atomic<bool>* cancel,
                  const std::function<void(uint64_t, uint64_t)>& progress, std::string& err)
    {
        if (!StartsWithI(url, "https://")) { err = "only HTTPS downloads are allowed"; return false; }
        std::wstring wurl = W(url);
        URL_COMPONENTS uc{ sizeof(uc) };
        wchar_t host[256], path[2048];
        uc.lpszHostName = host; uc.dwHostNameLength = 256;
        uc.lpszUrlPath = path; uc.dwUrlPathLength = 2048;
        if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &uc)) { err = "bad URL"; return false; }
        HINTERNET ses = WinHttpOpen(L"XO/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (!ses) { err = "network unavailable"; return false; }
        DWORD redirect = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
        WinHttpSetOption(ses, WINHTTP_OPTION_REDIRECT_POLICY, &redirect, sizeof(redirect));
        WinHttpSetTimeouts(ses, 15000, 15000, 30000, 60000);
        HINTERNET con = WinHttpConnect(ses, host, uc.nPort, 0);
        HINTERNET req = con ? WinHttpOpenRequest(con, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
        bool ok = false;
        if (req && WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(req, nullptr))
        {
            DWORD status = 0, sz = sizeof(status);
            WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &sz, WINHTTP_NO_HEADER_INDEX);
            uint64_t total = 0;
            wchar_t len[32]; sz = sizeof(len);
            if (WinHttpQueryHeaders(req, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX, len, &sz, WINHTTP_NO_HEADER_INDEX)) total = _wcstoui64(len, nullptr, 10);
            if (status != 200) err = Fmt("server answered %lu", status);
            else
            {
                HANDLE f = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
                if (f == INVALID_HANDLE_VALUE) err = "cannot write " + U(file);
                else
                {
                    std::vector<uint8_t> buf(1 << 16);
                    uint64_t got = 0;
                    ok = true;
                    for (;;)
                    {
                        if (cancel && cancel->load()) { ok = false; err = "cancelled"; break; }
                        DWORD n = 0;
                        if (!WinHttpReadData(req, buf.data(), (DWORD)buf.size(), &n)) { ok = false; err = "download interrupted"; break; }
                        if (n == 0) break;
                        DWORD w = 0;
                        if (!WriteFile(f, buf.data(), n, &w, nullptr) || w != n) { ok = false; err = "disk write failed"; break; }
                        got += n;
                        if (progress) progress(got, total);
                        if (got > 200ull * 1024 * 1024) { ok = false; err = "download larger than expected"; break; }
                    }
                    CloseHandle(f);
                    if (!ok) DeleteFileW(file.c_str());
                }
            }
        }
        else err = Fmt("could not reach the server (error %lu)", GetLastError());
        if (req) WinHttpCloseHandle(req);
        if (con) WinHttpCloseHandle(con);
        WinHttpCloseHandle(ses);
        return ok;
    }

    // ---- running things ------------------------------------------------------------------------------
    // As the signed-in user, unelevated (Open-Shell's settings import and its menu process must not run elevated).
    static bool RunAsUser(const std::wstring& exe, const std::wstring& args, bool wait, DWORD& code)
    {
        code = 0;
        std::wstring cmdline = L"\"" + exe + L"\"" + (args.empty() ? L"" : L" " + args);
        if (!Sys().elevated)
        {
            STARTUPINFOW si{ sizeof(si) }; PROCESS_INFORMATION pi{};
            if (!CreateProcessW(exe.c_str(), cmdline.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return false;
            if (wait) { WaitForSingleObject(pi.hProcess, 60000); GetExitCodeProcess(pi.hProcess, &code); }
            CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
            return true;
        }
        HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
        DWORD pid = 0;
        if (tray) GetWindowThreadProcessId(tray, &pid);
        HANDLE proc = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : nullptr;
        HANDLE tok = nullptr, dup = nullptr;
        if (proc && OpenProcessToken(proc, TOKEN_DUPLICATE | TOKEN_QUERY | TOKEN_ASSIGN_PRIMARY, &tok))
            DuplicateTokenEx(tok, TOKEN_ALL_ACCESS, nullptr, SecurityImpersonation, TokenPrimary, &dup);
        if (tok) CloseHandle(tok);
        if (proc) CloseHandle(proc);
        if (!dup) return false;
        STARTUPINFOW si{ sizeof(si) }; PROCESS_INFORMATION pi{};
        BOOL ok = CreateProcessWithTokenW(dup, 0, exe.c_str(), cmdline.data(), CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
        CloseHandle(dup);
        if (!ok) return false;
        if (wait) { WaitForSingleObject(pi.hProcess, 60000); GetExitCodeProcess(pi.hProcess, &code); }
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        return true;
    }

    static bool FindFile(const std::wstring& dir, const wchar_t* name, std::wstring& out, int depth = 0)
    {
        if (depth > 4) return false;
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) return false;
        bool found = false;
        do
        {
            if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
            std::wstring p = dir + L"\\" + fd.cFileName;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) found = FindFile(p, name, out, depth + 1);
            else if (!_wcsicmp(fd.cFileName, name)) { out = p; found = true; }
        } while (!found && FindNextFileW(h, &fd));
        FindClose(h);
        return found;
    }

    // Downloads the Fluent-Metro skin (HTTPS, verified against the pinned hash), unpacks it, and copies the
    // skin files into Open-Shell's Skins folder. Returns false (with err) if anything fails; the caller then
    // configures the menu with the built-in Immersive skin instead, so Open-Shell still works offline.
    static bool InstallFluentMetroSkin(const std::wstring& openShellPath, const LogFn& log, std::string& err)
    {
        auto L = [&](const std::string& s) { if (log) log("    " + s); };
        const std::wstring dl = Dir() + L"\\dl";
        EnsureDir(dl);
        const std::wstring zip = dl + L"\\" + W(kSkinZip);
        if (!FileExists(zip) || Sha256File(zip) != kSkinSha256)
        {
            if (!Download(kSkinUrl, zip, nullptr, nullptr, err)) { err = "skin download failed: " + err; return false; }
        }
        if (Sha256File(zip) != kSkinSha256) { DeleteFileW(zip.c_str()); err = "skin checksum mismatch (not the verified file)"; return false; }
        const std::wstring ex = dl + L"\\fluentmetro";
        EnsureDir(ex);
        RunResult r = Run(SystemExe(L"tar.exe"), L"-xf \"" + zip + L"\" -C \"" + ex + L"\"", 60000);
        std::wstring s7, s;
        if (r.exitCode != 0 || !FindFile(ex, L"Fluent-Metro.skin7", s7)) { err = "could not unpack the skin"; return false; }
        const std::wstring skins = openShellPath + L"Skins";
        EnsureDir(skins);
        if (!CopyFileW(s7.c_str(), (skins + L"\\Fluent-Metro.skin7").c_str(), FALSE)) { err = "could not copy the skin into Open-Shell\\Skins"; return false; }
        if (FindFile(ex, L"Fluent-Metro.skin", s)) CopyFileW(s.c_str(), (skins + L"\\Fluent-Metro.skin").c_str(), FALSE);
        L("Fluent-Metro skin installed to Open-Shell\\Skins");
        return true;
    }

    // ---- install / remove per tool -------------------------------------------------------------------
    static bool InstallOne(Comp c, const std::wstring& file, const LogFn& log, std::string& err)
    {
        auto L = [&](const std::string& s) { if (log) log("    " + s); };
        switch (c)
        {
        case Comp::Everything:
        {
            const std::wstring dir = ProgramFiles() + L"\\Everything";
            // Matches X-Lite: on demand, no autostart, no desktop icon; the service gives NTFS indexing without UAC.
            const std::wstring args = L"/S -install-options \"-app-data -disable-run-as-admin -install-service -install-start-menu-shortcuts "
                                      L"-uninstall-desktop-shortcut -uninstall-run-on-system-startup -uninstall-efu-association "
                                      L"-uninstall-folder-context-menu -uninstall-url-protocol -install-language 1033\" /D=" + dir;
            RunResult r = Run(file, args, 300000);
            if (!r.started || r.exitCode != 0) { err = Fmt("installer exited with %lu", r.exitCode); return false; }
            if (!FileExists(dir + L"\\Everything.exe")) { err = "Everything.exe not found after install"; return false; }
            L("Everything installed");
            return true;
        }
        case Comp::OpenShell:
        {
            const std::wstring logf = Dir() + L"\\openshell-install.log";
            RunResult r = Run(file, L"/qn /norestart ADDLOCAL=StartMenu NOSTART=1 /L*v \"" + logf + L"\"", 600000);
            if (!r.started || (r.exitCode != 0 && r.exitCode != 3010)) { err = Fmt("installer exited with %lu (log: %s)", r.exitCode, U(logf).c_str()); return false; }
            std::wstring path = RegStr(HKEY_LOCAL_MACHINE, L"Software\\OpenShell\\OpenShell", L"Path");
            if (path.empty()) path = ProgramFiles() + L"\\Open-Shell\\";
            if (path.back() != L'\\') path += L'\\';
            std::string skinErr;
            const bool fm = InstallFluentMetroSkin(path, log, skinErr);
            if (!fm) L("! modern skin unavailable (" + skinErr + "); using the built-in dark skin instead");
            const std::wstring xml = Dir() + L"\\openshell-startmenu.xml";
            if (xml.find(L' ') != std::wstring::npos) { err = "settings path contains a space"; return false; }
            WriteFileText(xml, OpenShellXml(fm));
            DWORD code = 0;
            if (!RunAsUser(path + L"StartMenu.exe", L"-xml " + xml, true, code) || code != 0) { err = Fmt("settings import failed (%lu)", code); return false; }
            RunAsUser(path + L"StartMenu.exe", L"-autorun", false, code);
            L(fm ? "Open-Shell installed with the Fluent-Metro dark skin" : "Open-Shell installed (built-in dark skin)");
            return true;
        }
        case Comp::BlurMica:
        {
            const std::wstring ex = Dir() + L"\\dl\\blurmica";
            EnsureDir(ex);
            RunResult r = Run(SystemExe(L"tar.exe"), L"-xf \"" + file + L"\" -C \"" + ex + L"\"", 60000);
            std::wstring dll;
            if (r.exitCode != 0 || !FindFile(ex, L"ExplorerBlurMica.dll", dll)) { err = "could not unpack ExplorerBlurMica"; return false; }
            const std::wstring dst = BlurDir();
            EnsureDir(dst);
            if (!CopyFileW(dll.c_str(), (dst + L"\\ExplorerBlurMica.dll").c_str(), FALSE)) { err = "could not copy the DLL (is Explorer using an older copy?)"; return false; }
            WriteFileText(dst + L"\\config.ini", BlurMicaIni());
            RunResult reg = Run(SystemExe(L"regsvr32.exe"), L"/s \"" + dst + L"\\ExplorerBlurMica.dll\"", 60000);
            if (reg.exitCode != 0) { err = Fmt("registration failed (%lu)", reg.exitCode); return false; }
            L("ExplorerBlurMica registered with X-Lite's acrylic settings");
            return true;
        }
        case Comp::StartAllBack:
        {
            const bool existing = HasStartAllBack();
            Engine engine;
            engine.Init();
            Journal journal;
            if (!journal.Open(Journal::DefaultDir(), "X-Lite StartAllBack settings"))
            {
                err = "could not start the StartAllBack undo journal";
                return false;
            }
            journal.BeginTweak("startallback-profile", true);
            auto apply = [&](const StartSetting& s) {
                return StartSettingMatches(s) || engine.Run(
                    dsl::reg(Hive::HKCU, R"(Software\StartIsBack)", s.name, s.value), &journal, err, nullptr);
            };
            bool ok = true;
            if (!existing)
            {
                // Set first-run preferences before the installer starts Explorer.
                ok = apply({ "LegacyTaskbar", 0 }) && apply({ "WelcomeShown", 3 });
                if (ok)
                {
                    const RunResult r = Run(file, L"/allusers /silent", 300000);
                    const bool installed = HasStartAllBack();
                    if (installed) SetByXO(c, true);
                    ok = r.started && r.exitCode == 0 && installed;
                    if (!ok) err = Fmt("StartAllBack installer failed (%lu)", r.exitCode);
                }
                if (ok) ok = apply({ "LegacyTaskbar", 0 });
            }
            for (const StartSetting& s : kStartSettings)
                if (ok) ok = apply(s);
            journal.Close();
            if (!ok)
            {
                int restored = 0, failed = 0, skipped = 0;
                Journal::Undo(journal.File(), engine, nullptr, restored, failed, skipped);
                if (failed) err += "; see Activity for the undo session";
                return false;
            }
            engine.BroadcastSettingsChange();
            L("StartAllBack configured from the X-Lite 22H2 reference");
            return true;
        }
        case Comp::ExplorerToolbar:
        case Comp::ExplorerMica:
        {
            const bool mica = c == Comp::ExplorerMica;
            const std::wstring id = WindhawkModId(c);
            const auto key = WindhawkModKey(id.c_str());
            if (mica && !(err = ExplorerMicaConflict()).empty()) return false;

            std::wstring cli = WindhawkCli();
            if (cli.empty())
            {
                if (HasWindhawk()) { err = "the installed Windhawk has no mod CLI"; return false; }
                const RunResult setup = Run(file, L"/S /STANDARD", 900000);
                cli = WindhawkCli();
                if (setup.exitCode != 0 || cli.empty())
                {
                    err = setup.timedOut ? "Windhawk setup timed out" : Fmt("Windhawk setup failed (%lu)", setup.exitCode);
                    return false;
                }
                L("Windhawk installed");
            }

            auto runMod = [&](const std::wstring& args) {
                const RunResult result = Run(cli, args, 300000);
                if (result.started && result.exitCode == 0) return true;
                err = result.timedOut ? "Windhawk command timed out" : Trim(result.output).substr(0, 220);
                if (err.empty()) err = Fmt("Windhawk command failed (%lu)", result.exitCode);
                return false;
            };
            const bool existing = KeyExists(HKEY_LOCAL_MACHINE, key);
            if (existing && !ByXO(c))
            {
                err = "manage the existing Explorer mod in Windhawk";
                return false;
            }
            if (mica && existing && RegStr(HKEY_LOCAL_MACHINE, key, L"Version") != L"1.7.1")
            {
                err = "this profile was tested with File Explorer Styler 1.7.1";
                return false;
            }
            if (!existing)
            {
                L(mica ? "Installing File Explorer Styler 1.7.1" : "Installing Classic Explorer navigation bar 1.0.9");
                if (!runMod(L"mod install " + id + (mica ? L" 1.7.1 --disabled" : L" 1.0.9 --disabled"))) return false;
                SetByXO(c, true);
            }
            std::wstring settings = L"mod settings set " + id;
            if (mica)
                for (const auto& setting : kExplorerMicaSettings)
                {
                    settings += std::wstring(L" \"") + setting.name + L"=";
                    for (const wchar_t* p = setting.value; *p; ++p)
                    {
                        if (*p == L'"') settings += L'\\';
                        settings += *p;
                    }
                    settings += L'"';
                }
            else
                settings += L" explorerStyle=classicNavigationBar";
            if (runMod(settings) && runMod(L"mod enable " + id) && WindhawkModConfigured(c, key))
                return true;
            if (err.empty()) err = "Windhawk did not report the requested Explorer settings";
            return false;
        }
        default: return false;
        }
    }

    static bool RemoveOne(Comp c, const LogFn& log, std::string& err)
    {
        auto L = [&](const std::string& s) { if (log) log("    " + s); };
        switch (c)
        {
        case Comp::Everything:
        {
            const std::wstring un = ProgramFiles() + L"\\Everything\\Uninstall.exe";
            RunResult r = FileExists(un) ? Run(un, L"/S", 300000) : RunResult{};
            if (!r.started)
            {
                std::wstring k, u;
                if (FindUninstall(L"Everything", k, u)) r = Run(SystemExe(L"cmd.exe"), L"/c " + u + L" /S", 300000);
            }
            if (!r.started || r.exitCode != 0) { err = "uninstaller failed"; return false; }
            L("Everything removed");
            return true;
        }
        case Comp::OpenShell:
        {
            std::wstring code, u;
            if (!FindUninstall(L"Open-Shell", code, u)) return true;
            RunResult r = Run(SystemExe(L"msiexec.exe"), L"/x " + code + L" /qn /norestart", 600000);
            if (r.exitCode != 0 && r.exitCode != 3010) { err = Fmt("msiexec exited with %lu", r.exitCode); return false; }
            L("Open-Shell removed");
            return true;
        }
        case Comp::BlurMica:
        {
            const std::wstring dll = BlurDir() + L"\\ExplorerBlurMica.dll";
            RunResult r = Run(SystemExe(L"regsvr32.exe"), L"/u /s \"" + dll + L"\"", 60000);
            if (r.exitCode != 0)
            {
                // Known upstream bug: unregister can fail. Remove the two keys it registers directly.
                RegDeleteTreeW(HKEY_LOCAL_MACHINE, (std::wstring(L"SOFTWARE\\Classes\\CLSID\\") + kBlurClsid).c_str());
                RegDeleteTreeW(HKEY_LOCAL_MACHINE, (std::wstring(L"SOFTWARE\\Classes\\Drive\\shellex\\FolderExtensions\\") + kBlurClsid).c_str());
                RegDeleteKeyW(HKEY_LOCAL_MACHINE, (std::wstring(L"SOFTWARE\\Classes\\Drive\\shellex\\FolderExtensions\\") + kBlurClsid).c_str());
            }
            L("ExplorerBlurMica unregistered");
            (void)err;
            return true;
        }
        case Comp::StartAllBack:
        {
            const std::wstring uninstaller = ProgramFiles() + L"\\StartAllBack\\StartAllBackCfg.exe";
            const RunResult r = Run(uninstaller, L"/uninstall /elevated /silent", 300000);
            if (!r.started || r.exitCode != 0 || HasStartAllBack())
            {
                err = Fmt("StartAllBack uninstaller failed (%lu)", r.exitCode);
                return false;
            }
            L("StartAllBack removed");
            return true;
        }
        case Comp::ExplorerToolbar:
        case Comp::ExplorerMica:
        {
            const std::wstring id = WindhawkModId(c);
            const auto key = WindhawkModKey(id.c_str());
            if (!KeyExists(HKEY_LOCAL_MACHINE, key)) return true;
            const std::wstring cli = WindhawkCli();
            if (cli.empty()) { err = "Windhawk's mod CLI is missing"; return false; }
            const RunResult removed = Run(cli, L"mod remove " + id + L" --yes", 300000);
            if (!removed.started || removed.exitCode != 0 || KeyExists(HKEY_LOCAL_MACHINE, key))
            {
                err = removed.timedOut ? "Windhawk mod removal timed out" : Fmt("Windhawk mod removal failed (%lu)", removed.exitCode);
                return false;
            }
            L(U(id) + " removed");
            return true;
        }
        default: return false;
        }
    }

    static void DeleteBlurFiles(const LogFn& log)
    {
        const std::wstring dir = BlurDir();
        for (const wchar_t* f : { L"\\ExplorerBlurMica.dll", L"\\config.ini" })
        {
            const std::wstring p = dir + f;
            if (FileExists(p) && !DeleteFileW(p.c_str()))
            {
                MoveFileExW(p.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
                if (log) log("    (a program still has ExplorerBlurMica loaded; it is deleted at the next restart)");
            }
        }
        RemoveDirectoryW(dir.c_str());
    }

    // ---- orchestration ---------------------------------------------------------------------------------
    Result Install(const Options& o)
    {
        Result res;
        g_sandbox = o.sandbox;
        auto say = [&](float p, const std::string& s) { if (o.progress) o.progress(p, s); if (o.log) o.log(s); };
        auto cancelled = [&] { return o.cancel && o.cancel->load(); };
        std::vector<Comp> todo;
        const bool useStartAllBack = !o.sandbox && Sys().build >= 22000 && o.comps[(int)Comp::StartAllBack];
        for (int i = 0; i < (int)Comp::Count; i++)
        {
            if (!o.comps[i]) continue;
            if (useStartAllBack && ((Comp)i == Comp::OpenShell || (Comp)i == Comp::BlurMica))
            {
                res.perTool.push_back({ Pkg((Comp)i).name, "skipped: StartAllBack selected" });
                continue;
            }
            if (!o.sandbox && (Comp)i == Comp::BlurMica && o.comps[(int)Comp::ExplorerMica])
            {
                res.perTool.push_back({ Pkg(Comp::BlurMica).name, "skipped: Explorer toolbar Mica selected" });
                continue;
            }
            const CompState st = Detect((Comp)i);
            if (st.status == Status::Conflict || st.status == Status::Unsupported || st.status == Status::Foreign)
            {
                const char* prefix = UsesWindhawk((Comp)i) ? "" : "skipped: ";
                res.perTool.push_back({ Pkg((Comp)i).name, std::string(prefix) + StatusLabel(st.status) + (st.detail.empty() ? "" : " (" + st.detail + ")") });
                continue;
            }
            if (!o.sandbox && (Comp)i == Comp::StartAllBack && Sys().otherAccount)
            {
                res.perTool.push_back({ Pkg((Comp)i).name, "open XO as the signed-in desktop user" });
                continue;
            }
            if (st.status == Status::Configured) { res.perTool.push_back({ Pkg((Comp)i).name, "already set up" }); continue; }
            todo.push_back((Comp)i);
        }
        if (todo.empty())
        {
            if (o.restartExplorer && !o.sandbox)
            {
                Engine e;
                e.Init();
                std::string err;
                if (!e.RestartExplorer(err)) res.perTool.emplace_back("Explorer restart", err);
            }
            res.ok = std::all_of(res.perTool.begin(), res.perTool.end(), [](const auto& t) {
                return t.second == "already set up" || t.second.rfind("skipped", 0) == 0;
            });
            return res;
        }

        // 1. download + verify everything before installing anything
        const std::wstring dl = Dir() + L"\\dl";
        EnsureDir(dl);
        std::vector<std::wstring> files(todo.size());
        std::wstring verifiedWindhawk;
        for (size_t i = 0; i < todo.size(); i++)
        {
            const Package& p = Pkg(todo[i]);
            if (cancelled()) return res;
            if (!o.sandbox && todo[i] == Comp::StartAllBack && HasStartAllBack()) continue;
            if (!o.sandbox && UsesWindhawk(todo[i]))
            {
                if (!WindhawkCli().empty()) continue;
                if (!verifiedWindhawk.empty()) { files[i] = verifiedWindhawk; continue; }
            }
            say(0.05f + 0.4f * (float)i / (float)todo.size(), Fmt("Downloading %s %s", p.name, p.version));
            if (o.sandbox) { Sleep(400); continue; }
            std::string url = p.url;
            files[i] = dl + L"\\" + W(url.substr(url.find_last_of('/') + 1));
            std::string err;
            if (!Download(url, files[i], o.cancel, [&](uint64_t got, uint64_t total) {
                    if (o.progress && total) o.progress(0.05f + 0.4f * ((float)i + (float)got / (float)total) / (float)todo.size(), Fmt("Downloading %s  %.1f / %.1f MB", p.name, got / 1048576.0, total / 1048576.0));
                }, err))
            {
                res.perTool.push_back({ p.name, "download failed: " + err });
                return res;
            }
            const std::string h = Sha256File(files[i]);
            if (h != p.sha256)
            {
                DeleteFileW(files[i].c_str());
                res.perTool.push_back({ p.name, "checksum mismatch: the download is not the verified file, nothing was installed" });
                if (o.log) o.log("  ! " + std::string(p.name) + " SHA-256 " + h + " does not match the pinned " + p.sha256);
                return res;
            }
            if (o.log) o.log(std::string("  verified ") + p.name + " (SHA-256 matches)");
            if (UsesWindhawk(todo[i])) verifiedWindhawk = files[i];
        }

        // 2. install + configure
        bool anyOk = false, needExplorer = o.restartExplorer;
        for (size_t i = 0; i < todo.size(); i++)
        {
            const Package& p = Pkg(todo[i]);
            if (cancelled()) break;
            say(0.5f + 0.4f * (float)i / (float)todo.size(), Fmt("Installing %s", p.name));
            std::string err;
            bool ok;
            if (o.sandbox) { Sleep(500); SandSet(todo[i], 1); ok = true; }
            else ok = InstallOne(todo[i], files[i], o.log, err);
            if (ok)
            {
                if (o.sandbox || todo[i] != Comp::StartAllBack) SetByXO(todo[i], true);
                anyOk = true;
                needExplorer |= todo[i] != Comp::Everything;
            }
            res.perTool.push_back({ p.name, ok ? "ok" : err });
        }

        // 3. one Explorer restart, then verify
        if (needExplorer && !o.sandbox)
        {
            say(0.92f, "Restarting Explorer");
            Engine e;
            e.Init();
            std::string err;
            if (!e.RestartExplorer(err)) res.perTool.emplace_back("Explorer restart", err);
        }
        for (auto& t : res.perTool)
            for (Comp c : todo)
                if (t.first == Pkg(c).name && t.second == "ok")
                {
                    const CompState st = Detect(c);
                    if (st.status != Status::Configured && st.status != Status::Installed) t.second = "installed, but not detected afterwards";
                }
        // downloads are no longer needed
        for (const std::wstring& f : files) if (!f.empty()) DeleteFileW(f.c_str());
        say(1.0f, "Done");
        res.ok = anyOk;
        for (auto& t : res.perTool) if (t.second != "ok" && t.second != "already set up" && t.second.rfind("skipped", 0) != 0) res.ok = false;
        return res;
    }

    Result Remove(const Options& o)
    {
        Result res;
        g_sandbox = o.sandbox;
        bool needExplorer = false, removedBlurMica = false;
        // reverse order of install
        for (int i = (int)Comp::Count - 1; i >= 0; i--)
        {
            const Comp c = (Comp)i;
            if (!o.comps[i]) continue;
            const CompState st = Detect(c);
            if (!st.byXO || st.status == Status::NotInstalled) continue;   // never remove what XO did not install
            if (o.progress) o.progress(1.0f - (float)(i + 1) / (float)Comp::Count, Fmt("Removing %s", Pkg(c).name));
            std::string err;
            bool ok;
            if (o.sandbox) { Sleep(300); SandSet(c, 0); ok = true; }
            else ok = RemoveOne(c, o.log, err);
            if (ok) SetByXO(c, false);
            needExplorer |= ok && (c == Comp::BlurMica || UsesWindhawk(c));
            removedBlurMica |= ok && c == Comp::BlurMica;
            res.perTool.push_back({ Pkg(c).name, ok ? "removed" : err });
        }
        if (needExplorer && !o.sandbox)
        {
            Engine e;
            e.Init();
            std::string err;
            if (!e.RestartExplorer(err)) res.perTool.emplace_back("Explorer restart", err);
            if (removedBlurMica) DeleteBlurFiles(o.log);
        }
        res.ok = true;
        for (auto& t : res.perTool) if (t.second != "removed") res.ok = false;
        if (o.progress) o.progress(1.0f, "Done");
        return res;
    }
}
