#include "look.h"
#include "catalog_dsl.h"
#include "engine.h"
#include "journal.h"
#include "sysinfo.h"
#include "util.h"
#include <windows.h>
#include <shlobj.h>
#include <span>

namespace xo::look
{
    namespace
    {
        struct Asset { const wchar_t* path; const char* hash; DWORD size; };
        constexpr const char* kCursorKey = R"(Control Panel\Cursors)";
        constexpr const char* kRoles[] = {
            "Arrow", "Help", "AppStarting", "Wait", "Crosshair", "IBeam", "NWPen", "No", "SizeNS",
            "SizeWE", "SizeNWSE", "SizeNESW", "SizeAll", "UpArrow", "Hand", "Person", "Pin",
        };
        constexpr const wchar_t* kDefaults[] = {
            L"aero_arrow.cur", L"aero_helpsel.cur", L"aero_working.ani", L"aero_busy.ani", L"", L"",
            L"aero_pen.cur", L"aero_unavail.cur", L"aero_ns.cur", L"aero_ew.cur", L"aero_nwse.cur",
            L"aero_nesw.cur", L"aero_move.cur", L"aero_up.cur", L"aero_link.cur", L"person_r.cur", L"pin_r.cur",
        };

        constexpr Asset kDarkElegant[] = {
            { LR"(DarkElegant\Arrow.cur)", "47798718b80927029f9745821fe987fb272f5e51915d14fda58a303a4c43a348", 4286 },
            { LR"(DarkElegant\Help.cur)", "f1bfbc8fcd9a340212a224b9b08cc1fa18326a8d16e6ccd461934009c4ba1975", 4286 },
            { LR"(DarkElegant\AppStarting.ani)", "50d61234a606275451da0fa97ff59e3bc6c79575fc56f4b35d7139c9d2b2139f", 34500 },
            { LR"(DarkElegant\Wait.ani)", "2e45cde9b0adb7586521c046f20613415f65add6b5377758774c4a6accbe5ed4", 34500 },
            { LR"(DarkElegant\Cross.cur)", "cd296550b7f12f8db021d113bdf278329fafa1e5b5404cca12ca3ac913f9db6f", 4286 },
            { LR"(DarkElegant\IBeam.cur)", "5204e07099a086fba2eb7d44e618f48e45ec0672f6856e3770726741afd7b0b3", 4286 },
            { LR"(DarkElegant\Handwriting.cur)", "27c75279515cb3ac00a65fed5a2093e5a0dea225f1c1bd5ec6646cc9f318457a", 4286 },
            { LR"(DarkElegant\NO.cur)", "94ce87caf2364d1c3b14f3db977c97b28fbf0ba66e3da5cfb546d48e81c1cd1d", 4286 },
            { LR"(DarkElegant\SizeNS.cur)", "952ebbe7e7be0d9db5d0a8586a17f9b29f5a057f3197cd317de4bbfb9729130f", 4286 },
            { LR"(DarkElegant\SizeWE.cur)", "30dd930ab60d44ad9f8c590353307a592b7255fcef829e1c8d1fcac39cc8ffbf", 4286 },
            { LR"(DarkElegant\SizeNWSE.cur)", "ae9d6d2925e78ba8526766ff0d86a586cf6d16994c3f3b1d1153ce47e3cb244d", 4286 },
            { LR"(DarkElegant\SizeNESW.cur)", "e8da7aa81d1fa4e05c9f0269a4f35e91928e948d622328f6720958b3792f2248", 4286 },
            { LR"(DarkElegant\SizeAll.cur)", "2170f3c28550a7b3f5686d7df7a1ced57ca0bb5e960bfb1b03454faa282bfe88", 4286 },
            { LR"(DarkElegant\UpArrow.cur)", "74f00859c08bc84beda89dd3afecf82cbd2eedeb436afe40b02fc567fa0440a3", 4286 },
            { LR"(DarkElegant\Hand.cur)", "2930fbcc8fe0704539b144cf9e8b98803e738629405b44c63c2c6794193b4478", 4286 },
            { nullptr, nullptr, 0 },
            { nullptr, nullptr, 0 },
        };
        constexpr Asset kDarkCrystal[] = {
            { LR"(DarkCrystal\pointer.cur)", "40df7b58cbadae57481fa19648536b74d06c8fa7edf8cf16f2389d43890df192", 16958 },
            { LR"(DarkCrystal\help.cur)", "963d4843b7965c530a4b436ab456b945b7b4d6f1fa9d93af71583b741272f526", 16958 },
            { LR"(DarkCrystal\work.ani)", "8af3eec7bab057509486ed695c74073ba692b2597c3f1cf7e2a3402942cc6709", 271596 },
            { LR"(DarkCrystal\busy.ani)", "d2e29894a020ecffb28830991f18f06d00b7d67d1e0b3c3d441112c8c773d0e8", 305536 },
            { LR"(DarkCrystal\cross.cur)", "feb3502d9df7465ff8d5a9c99cf722bb7de38ca2ac0a7933704c98a51e51cf22", 16958 },
            { LR"(DarkCrystal\text.cur)", "7dc6077cd4379549a3d9413e80190fdfb677e16621c03f78a95fbe28129d0f44", 16958 },
            { LR"(DarkCrystal\handwriting.cur)", "ad1f4fe90feafb486be9a5560b4693bd9e84e07fd0d1c46711b880f052be77a8", 16958 },
            { LR"(DarkCrystal\unavailiable.ani)", "e0fceb7c9fd48e485fb4298d4b29b98d1650755fb787be09813ff1beef430d4a", 203716 },
            { LR"(DarkCrystal\vert.cur)", "ecb3699d01d37d875db995fe117d4fa208086772039a7aa8e20db9a3fb9757ac", 16958 },
            { LR"(DarkCrystal\horz.cur)", "f5ef89e71599c244f876284cdf0fa500b3b2e6c15ee3724e922bf3a38725794e", 16958 },
            { LR"(DarkCrystal\dgn1.cur)", "a995cb9542d6b1c89b6c4ac1cecbf122595b6f0bb6f2aa4b36a83352ef8de497", 16958 },
            { LR"(DarkCrystal\dgn2.cur)", "cd01e39d857c9e4878ed7ab576568812a4389fa0316b923c02e9a95cf0db8e4b", 16958 },
            { LR"(DarkCrystal\move.cur)", "d5b81df2ca0525e8cb60c642ac9f2d7ebc445ca611db3ad1d86670331f158e19", 16958 },
            { LR"(DarkCrystal\alternate.cur)", "cd54b59b4dec06801d6fd8f877dda9b19ebd51f9e751780f7800acc4e40e2a5e", 16958 },
            { LR"(DarkCrystal\link.cur)", "33d9c10681392c6f0313adf56d2328a350b8eb259f0f9db74e2eee585986a711", 16958 },
            { LR"(DarkCrystal\person.cur)", "3dc01bd653ec0a23c464b5e7b71e3be67d3e2b8fdd55a6a56a5a7659466a88b2", 16958 },
            { LR"(DarkCrystal\pin.cur)", "5e80d4dacf674406d1f3d5e3c71170be3ed60b4d7185d493934df4b25b874c92", 16958 },
        };
        constexpr Asset kWallpaper{ L"img0.jpg", "fad94a7f26651b46a293e6e41ecbe888074a87b6badf253fcff7a3d4dfa77d12", 200421 };

        static_assert(std::size(kRoles) == std::size(kDefaults));
        static_assert(std::size(kRoles) == std::size(kDarkElegant) && std::size(kRoles) == std::size(kDarkCrystal));

        std::wstring AssetSource() { return ExeDir() + L"\\appearance\\"; }

        std::wstring AssetStore()
        {
            PWSTR root = nullptr;
            if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &root))) return {};
            std::wstring path = std::wstring(root) + L"\\XO\\Appearance\\Optimum11V3\\";
            CoTaskMemFree(root);
            return path;
        }

        bool Verified(const std::wstring& path, const Asset& asset)
        {
            WIN32_FILE_ATTRIBUTE_DATA info{};
            return GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &info) &&
                !(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                info.nFileSizeHigh == 0 && info.nFileSizeLow == asset.size &&
                Sha256File(path) == asset.hash;
        }

        bool HasSet(const std::wstring& root, std::span<const Asset> assets)
        {
            for (const Asset& asset : assets)
                if (asset.path && !Verified(root + asset.path, asset)) return false;
            return true;
        }

        bool StoreAsset(const std::wstring& store, const Asset& asset, std::wstring& path, std::string& err)
        {
            if (store.empty()) { err = "The local appearance folder is unavailable"; return false; }
            path = store + asset.path;
            if (Verified(path, asset)) return true;
            const std::wstring source = AssetSource() + asset.path;
            if (!Verified(source, asset)) { err = "Missing or invalid appearance file: " + U(asset.path); return false; }
            const std::wstring parent = path.substr(0, path.find_last_of(L'\\'));
            if (!EnsureDir(parent) || !CopyFileW(source.c_str(), path.c_str(), FALSE) || !Verified(path, asset))
            {
                err = "Could not save " + U(asset.path) + " in your local profile";
                return false;
            }
            return true;
        }

        bool ApplyWallpaper(Engine& engine, Journal& journal, const std::wstring& store, std::string& err)
        {
            if (engine.Options().sandbox)
            {
                journal.BeginTweak("xlite-wallpaper", true);
                return engine.Run(dsl::regSz(Hive::HKCU, R"(Control Panel\Desktop)", "Wallpaper", "XO demo wallpaper"), &journal, err, nullptr);
            }
            std::wstring path;
            if (!StoreAsset(store, kWallpaper, path, err)) return false;
            wchar_t current[MAX_PATH]{};
            if (!SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, current, 0))
            {
                err = "Could not read the current wallpaper";
                return false;
            }
            std::wstring previous = current;
            if (!previous.empty())
            {
                // Windows can replace its cached wallpaper at the same path on the next change.
                const size_t dot = previous.find_last_of(L'.');
                const size_t slash = previous.find_last_of(L'\\');
                const std::wstring extension = dot != std::wstring::npos && (slash == std::wstring::npos || dot > slash)
                    ? previous.substr(dot) : L".jpg";
                const std::wstring backup = journal.File() + L"-wallpaper" + extension;
                if (!CopyFileW(previous.c_str(), backup.c_str(), TRUE))
                {
                    err = "Could not back up the current wallpaper";
                    return false;
                }
                previous = backup;
            }
            journal.BeginTweak("xlite-wallpaper", true);
            journal.Wallpaper(previous);
            return engine.SetWallpaper(path, err);
        }

        bool ApplyPointers(Pointer pointer, Engine& engine, Journal& journal, const std::wstring& store, std::string& err)
        {
            const bool isDefault = pointer == Pointer::WindowsDefault;
            const bool elegant = pointer == Pointer::DarkElegant;
            const char* label = isDefault ? "Windows Default" : elegant ? "Dark Elegant" : "Dark Crystal";
            const auto custom = elegant ? std::span(kDarkElegant) : std::span(kDarkCrystal);
            const bool sandbox = engine.Options().sandbox;
            std::vector<std::wstring> paths(std::size(kRoles));
            for (size_t i = 0; i < paths.size(); ++i)
            {
                if (isDefault)
                {
                    if (*kDefaults[i]) paths[i] = L"%SystemRoot%\\Cursors\\" + std::wstring(kDefaults[i]);
                }
                else if (const Asset& asset = custom[i]; asset.path)
                {
                    if (sandbox) paths[i] = asset.path;
                    else if (!StoreAsset(store, asset, paths[i], err)) return false;
                }
            }
            journal.BeginTweak("xlite-pointers", true);
            for (size_t i = 0; i < paths.size(); ++i)
            {
                const std::string value = U(paths[i]);
                if (!engine.Run(dsl::regExpand(Hive::HKCU, kCursorKey, kRoles[i], value.c_str()), &journal, err, nullptr))
                    return false;
            }
            if (!engine.Run(dsl::regSz(Hive::HKCU, kCursorKey, "", label), &journal, err, nullptr) ||
                !engine.Run(dsl::reg(Hive::HKCU, kCursorKey, "Scheme Source", isDefault ? 2 : 1), &journal, err, nullptr))
                return false;
            return engine.ReloadCursors(err);
        }
    }

    AppearanceAssets FindAppearanceAssets()
    {
        const std::wstring source = AssetSource(), store = AssetStore();
        AppearanceAssets available;
        if (Verified(source + kWallpaper.path, kWallpaper)) available.wallpaper = source + kWallpaper.path;
        else if (!store.empty() && Verified(store + kWallpaper.path, kWallpaper)) available.wallpaper = store + kWallpaper.path;
        available.darkElegant = HasSet(source, kDarkElegant) || (!store.empty() && HasSet(store, kDarkElegant));
        available.darkCrystal = HasSet(source, kDarkCrystal) || (!store.empty() && HasSet(store, kDarkCrystal));
        return available;
    }

    Appearance ReadAppearance(Engine& engine)
    {
        Appearance selected;
        using dsl::regSz;
        const Probe pointer = engine.ProbeAction(regSz(Hive::HKCU, kCursorKey, "", ""));
        if (pointer.current == "\"Windows Default\"") selected.pointer = Pointer::WindowsDefault;
        else if (pointer.current == "\"Dark Elegant\"") selected.pointer = Pointer::DarkElegant;
        else if (pointer.current == "\"Dark Crystal\"") selected.pointer = Pointer::DarkCrystal;

        const Probe wallpaper = engine.ProbeAction(regSz(Hive::HKCU, R"(Control Panel\Desktop)", "Wallpaper", "XO demo wallpaper"));
        if (engine.Options().sandbox) selected.wallpaper = wallpaper.r == ProbeResult::Match;
        else if (wallpaper.current.size() > 2 && wallpaper.current.front() == '"' && wallpaper.current.back() == '"')
        {
            const auto source = W(wallpaper.current.substr(1, wallpaper.current.size() - 2));
            const auto store = AssetStore();
            selected.wallpaper = (!store.empty() && _wcsicmp(source.c_str(), (store + kWallpaper.path).c_str()) == 0) ||
                _wcsicmp(source.c_str(), (AssetSource() + kWallpaper.path).c_str()) == 0;
        }
        return selected;
    }

    Result ApplyAppearance(const Appearance& selection, Engine& engine, const std::wstring& journalDir)
    {
        Result result;
        if (!engine.Options().sandbox && Sys().otherAccount)
        {
            result.perTool.emplace_back("Appearance", "Open XO as the signed-in desktop user");
            return result;
        }
        if (!selection.wallpaper && selection.pointer == Pointer::Keep) return result;
        const std::wstring store = engine.Options().sandbox ? std::wstring{} : AssetStore();
        auto apply = [&](const char* name, auto change) {
            Journal journal;
            std::string err;
            if (!journal.Open(journalDir, std::string("X-Lite ") + name))
            {
                result.perTool.emplace_back(name, "Could not start the undo journal");
                return false;
            }
            const bool ok = change(journal, err);
            journal.Close();
            if (!ok)
            {
                int restored = 0, failed = 0, skipped = 0;
                Journal::Undo(journal.File(), engine, nullptr, restored, failed, skipped);
                if (failed) err += ". Open Activity to retry undo";
            }
            result.perTool.emplace_back(name, ok ? "applied" : err);
            return ok;
        };
        result.ok = true;
        if (selection.wallpaper)
            result.ok &= apply("Wallpaper", [&](Journal& j, std::string& err) { return ApplyWallpaper(engine, j, store, err); });
        if (selection.pointer != Pointer::Keep)
            result.ok &= apply("Pointer scheme", [&](Journal& j, std::string& err) { return ApplyPointers(selection.pointer, engine, j, store, err); });
        return result;
    }
}
