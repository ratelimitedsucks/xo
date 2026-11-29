// Desktop preview from the latest scan, with staged actions overlaid for the proposed result.
#include "views.h"
#include "ui.h"
#include "gfx.h"
#include "sysinfo.h"
#include "util.h"
#include "window.h"
#include "../res/preview_ids.h"
#include <dwmapi.h>
#include <map>
#include <set>

using namespace ui;
using namespace xo;

namespace views
{
    struct Desk
    {
        bool dark = false, transparency = true;
        bool win11 = true, cortana = false;
        bool taskbarLeft = false;
        int  search = 2;                // 0 hidden, 1 icon, 2 box, 3 icon+label
        bool taskView = true, widgets = true, copilot = true;
        bool seconds = false;
        bool recommended = true, webSearch = true;
        bool extensions = false, hidden = false, thisPC = false, compact = false;
        bool classicMenu = false;
        bool edge = true, store = true;
        std::set<std::string> removedApps;
        bool thisPcIcon = false, xliteWallpaper = false;
        look::Pointer pointer = look::Pointer::Keep;
        std::vector<std::string> extras;    // added desktop context-menu entries
    };

    static Desk Compute(bool after)
    {
        // Read each actual probe, including values belonging to partially applied tweaks.
        using Values = std::map<std::string, std::string>;
        Values values;
        Desk d;
        d.win11 = g_app.demo || Sys().win11;
        auto key = [](const Action& a) {
            return Lower(std::string(a.hive == Hive::HKLM ? "lm|" : "cu|") + a.key + "|" + a.name);
        };
        auto addApp = [&](const Action& a) {
            const std::string name = Lower(a.key);
            if (name == "microsoft.windowsstore") d.store = false;
            else d.removedApps.insert(name);
        };
        for (const Row& row : g_app.rows)
        {
            if (row.state == State::NotApplicable) continue;
            const Tweak& tweak = *row.t;
            const auto& actions = tweak.detect.empty() ? tweak.apply : tweak.detect;
            for (size_t i = 0; i < actions.size() && i < row.probes.size(); ++i)
            {
                const Action& a = actions[i];
                const Probe& probe = row.probes[i];
                if (probe.error || probe.r == ProbeResult::Unobservable) continue;
                if ((a.op == Op::RegSet || a.op == Op::RegDel) && probe.current != "not set")
                {
                    const std::string& value = probe.current;
                    values[key(a)] = value.size() >= 2 && value.front() == '"' && value.back() == '"'
                        ? value.substr(1, value.size() - 2) : value;
                }
                if (a.op == Op::AppxRemove && probe.r == ProbeResult::Absent) addApp(a);
                if (tweak.id == "edge-remove" && a.op == Op::ProbeFileAbsent && probe.r == ProbeResult::Match) d.edge = false;
            }
        }
        // Apply in the same order as XO's worker. Reverting can also explicitly write a value.
        if (after)
        for (const Row& row : g_app.rows)
        {
            if (!row.pending || row.state == State::NotApplicable) continue;
            const Tweak& tweak = *row.t;
            if (row.pending > 0 && tweak.id == "edge-remove") d.edge = false;
            const auto actions = row.pending > 0 ? tweak.apply : Engine::RevertActions(tweak);
            for (const Action& a : actions)
            {
                const std::string k = key(a);
                if (a.op == Op::RegSet)
                    values[k] = a.type == RegType::Dword ? std::to_string(a.num) : a.str;
                else if (a.op == Op::RegDel)
                    values.erase(k);
                else if (a.op == Op::RegDelKey)
                {
                    const std::string stem = k.substr(0, k.size() - 1);
                    std::erase_if(values, [&](const auto& entry) {
                        return entry.first.starts_with(stem + "|") || entry.first.starts_with(stem + "\\");
                    });
                }
                else if (a.op == Op::AppxRemove) addApp(a);
            }
        }
        d.xliteWallpaper = g_app.currentAppearance.wallpaper;
        d.pointer = g_app.currentAppearance.pointer;
        if (after)
        {
            if (g_ui.wallpaperChoice && !g_app.appearanceAssets.wallpaper.empty()) d.xliteWallpaper = true;
            if (g_ui.pointerChoice) d.pointer = static_cast<look::Pointer>(g_ui.pointerChoice);
        }
        for (const auto& [k, label] : values)
        {
            if (!k.ends_with('|') || k.find("desktopbackground\\shell\\") == std::string::npos ||
                k.find("\\command|") != std::string::npos || label.empty() || label.starts_with('@') || label.size() >= 40) continue;
            if (std::find(d.extras.begin(), d.extras.end(), label) == d.extras.end()) d.extras.push_back(label);
        }
        auto get = [&](const char* key, const char* name, const char* def, const char* hive = "cu|") {
            auto it = values.find(Lower(std::string(hive) + key + "|" + name));
            return it == values.end() ? std::string(def) : it->second;
        };
        const char* ADV = "software\\microsoft\\windows\\currentversion\\explorer\\advanced";
        const char* PERS = "software\\microsoft\\windows\\currentversion\\themes\\personalize";
        d.taskbarLeft = !d.win11 || get(ADV, "TaskbarAl", "1") == "0";
        d.search = atoi(get("software\\microsoft\\windows\\currentversion\\search", "SearchboxTaskbarMode", "2").c_str());
        d.taskView = get(ADV, "ShowTaskViewButton", "1") != "0";
        d.widgets = d.win11
            ? get(ADV, "TaskbarDa", "1") != "0" && get("software\\policies\\microsoft\\dsh", "AllowNewsAndInterests", "1", "lm|") != "0"
            : get("software\\microsoft\\windows\\currentversion\\feeds", "ShellFeedsTaskbarViewMode", "0") != "2";
        if (d.win11 && d.removedApps.count("microsoftwindows.client.webexperience")) d.widgets = false;
        d.cortana = !d.win11 && get(ADV, "ShowCortanaButton", "1") != "0";
        d.copilot = d.win11 && get(ADV, "ShowCopilotButton", "1") != "0" && get("software\\policies\\microsoft\\windows\\windowscopilot", "TurnOffWindowsCopilot", "0") != "1";
        d.seconds = get(ADV, "ShowSecondsInSystemClock", "0") == "1";
        d.recommended = d.win11 && get("software\\microsoft\\windows\\currentversion\\explorer", "ShowRecommendations", "1") != "0" &&
                        get(ADV, "Start_IrisRecommendations", "1") != "0" && get(ADV, "Start_TrackDocs", "1") != "0" &&
                        get("software\\policies\\microsoft\\windows\\explorer", "HideRecommendedSection", "0") != "1" &&
                        get("software\\microsoft\\policymanager\\current\\device\\start", "HideRecommendedSection", "0", "lm|") != "1";
        d.webSearch = get("software\\microsoft\\windows\\currentversion\\search", "BingSearchEnabled", "1") != "0" &&
                      get("software\\policies\\microsoft\\windows\\explorer", "DisableSearchBoxSuggestions", "0") != "1";
        d.extensions = get(ADV, "HideFileExt", "1") == "0";
        d.hidden = get(ADV, "Hidden", "2") == "1";
        d.thisPC = get(ADV, "LaunchTo", "2") == "1";
        d.compact = get(ADV, "UseCompactMode", "0") == "1";
        d.dark = get(PERS, "AppsUseLightTheme", "1") == "0" || get(PERS, "SystemUsesLightTheme", "1") == "0";
        d.transparency = get(PERS, "EnableTransparency", "1") != "0";
        d.classicMenu = !d.win11 || values.count("cu|software\\classes\\clsid\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}\\inprocserver32|") != 0;
        d.thisPcIcon = get("software\\microsoft\\windows\\currentversion\\explorer\\hidedesktopicons\\newstartpanel", "{20D04FE0-3AEA-1069-A2D8-08002B30309D}", "1") == "0";
        if (d.search < 0 || d.search > 3) d.search = 2;
        return d;
    }

    namespace
    {
        Texture desktopCapture, wallpaper, references[3];
        std::wstring wallpaperPath;
        HMONITOR captureMonitor = nullptr;
        bool captureFailed = false;
        constexpr UINT_PTR kCaptureTimer = 0x584f;

        void CALLBACK CaptureTimer(HWND hwnd, UINT, UINT_PTR timer, DWORD)
        {
            KillTimer(hwnd, timer);
            DwmFlush();
            Texture captured = gfx::CaptureDisplay(captureMonitor);
            captureFailed = !captured;
            if (captured)
            {
                desktopCapture.Release();
                desktopCapture = captured;
            }
            if (AppWindow* win = AppWindow::Main()) win->Show(SW_SHOW);
        }

        void StartCapture(AppWindow& win)
        {
            captureMonitor = MonitorFromWindow(win.hwnd, MONITOR_DEFAULTTONEAREST);
            captureFailed = !SetTimer(win.hwnd, kCaptureTimer, 250, CaptureTimer);
            if (!captureFailed) ShowWindow(win.hwnd, SW_HIDE);
        }

        const Texture* PreviewImage(const Desk& desk, bool proposed)
        {
            const int reference = g_ui.previewSurface;
            if (proposed && reference)
            {
                constexpr int ids[] = { IDR_PREVIEW_START, IDR_PREVIEW_EXPLORER, IDR_PREVIEW_CONTEXT };
                Texture& texture = references[reference - 1];
                if (!texture) texture = gfx::LoadImageResource(ids[reference - 1]);
                return &texture;
            }
            if (!proposed && desktopCapture) return &desktopCapture;

            std::wstring path;
            if (proposed && desk.xliteWallpaper && !g_app.appearanceAssets.wallpaper.empty())
                path = g_app.appearanceAssets.wallpaper;
            else if (!g_app.demo)
            {
                wchar_t current[MAX_PATH]{};
                if (SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, current, 0)) path = current;
            }
            if (path != wallpaperPath)
            {
                wallpaper.Release();
                if (!path.empty()) wallpaper = gfx::LoadImage(path.c_str());
                wallpaperPath = std::move(path);
            }
            return &wallpaper;
        }
    }

    void ReleasePreview()
    {
        desktopCapture.Release();
        wallpaper.Release();
        for (Texture& texture : references) texture.Release();
    }
    void Preview(ImVec2 a, ImVec2 b)
    {
        ImVec2 o = BeginScroll("##preview", a, ImVec2(b.x - a.x, b.y - a.y));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float padX = S(36);
        const float x0 = o.x + padX, W = b.x - a.x - padX * 2 - S(6);
        float y = o.y + S(32);
        y += PageTitle(dl, ImVec2(x0, y), "", "Desktop preview",
                       "View a capture of your display, your selected wallpaper, or screenshots from the X-Lite reference VM.", W) + S(20);
        static const char* modes[] = { "Current desktop", "Proposed changes" };
        int mode = g_ui.previewAfter ? 1 : 0;
        if (Segmented("##pmode", ImVec2(x0, y), fminf(W, S(380)), S(42), &mode, modes, 2, 11)) g_ui.previewAfter = mode == 1;
        y += S(58);
        if (g_ui.previewAfter)
        {
            static const char* surfaces[] = { "Wallpaper", "Start", "Explorer", "Right-click" };
            Segmented("##preview-surface", ImVec2(x0, y), fminf(W, S(440)), S(36), &g_ui.previewSurface, surfaces, 4, 11);
        }
        else if (AppWindow* win = AppWindow::Main(); win && !win->offscreen)
        {
            if (Button("##capture-desktop", ImVec2(x0, y), ImVec2(S(174), S(36)), desktopCapture ? "Refresh capture" : "Capture display"))
                StartCapture(*win);
            TextClip(dl, FBody, 13, ImVec2(x0 + S(190), y + S(9)), fmaxf(0.0f, W - S(190)), P.dim,
                     "XO briefly hides. Visible windows may be included. The capture stays in memory.");
        }
        y += S(51);

        const Desk now = Compute(false), after = Compute(true);
        const Desk& d = g_ui.previewAfter ? after : now;
        // differences
        std::vector<std::string> diff;
        auto chk = [&](bool x, bool yv, const char* on, const char* off) { if (x != yv) diff.push_back(yv ? on : off); };
        chk(now.xliteWallpaper, after.xliteWallpaper, "X-Lite wallpaper selected", "Current wallpaper");
        if (now.pointer != after.pointer)
        {
            switch (after.pointer)
            {
            case look::Pointer::WindowsDefault: diff.emplace_back("Windows Default pointer"); break;
            case look::Pointer::DarkElegant: diff.emplace_back("Dark Elegant pointer"); break;
            case look::Pointer::DarkCrystal: diff.emplace_back("Dark Crystal pointer"); break;
            default: break;
            }
        }
        chk(now.taskbarLeft, after.taskbarLeft, "Taskbar aligned left", "Taskbar centred");
        chk(now.dark, after.dark, "Dark mode", "Light mode");
        chk(now.transparency, after.transparency, "Transparency on", "Transparency off");
        if (now.search != after.search) diff.push_back(after.search == 0 ? "Search hidden on taskbar" : after.search == 1 ? "Search as an icon" : "Search box on taskbar");
        chk(now.taskView, after.taskView, "Task View button shown", "Task View button hidden");
        chk(now.widgets, after.widgets, now.win11 ? "Widgets shown" : "News and interests shown",
                                      now.win11 ? "Widgets hidden" : "News and interests hidden");
        chk(now.cortana, after.cortana, "Cortana button shown", "Cortana button hidden");
        chk(now.copilot, after.copilot, "Copilot shown", "Copilot hidden");
        chk(now.seconds, after.seconds, "Clock shows seconds", "Clock without seconds");
        chk(now.recommended, after.recommended, "Start shows Recommended", "Start without Recommended");
        chk(now.webSearch, after.webSearch, "Web results in Start search", "No web results in Start search");
        chk(now.extensions, after.extensions, "File extensions visible", "File extensions hidden");
        chk(now.hidden, after.hidden, "Hidden files visible", "Hidden files hidden");
        chk(now.thisPC, after.thisPC, "Explorer opens This PC", now.win11 ? "Explorer opens Home" : "Explorer opens Quick access");
        chk(now.compact, after.compact, "Compact Explorer rows", "Roomy Explorer rows");
        chk(now.classicMenu, after.classicMenu, "Classic right-click menu", "Windows 11 right-click menu");
        chk(now.edge, after.edge, "Edge present", "Edge removed");
        chk(now.store, after.store, "Microsoft Store present", "Microsoft Store removed");
        if (now.removedApps != after.removedApps) diff.push_back("Inbox app selection changed");
        if (after.extras != now.extras) diff.push_back("Desktop right-click entries changed");

        const bool sideBySide = W >= S(845);
        const float gap = S(16);
        const float panelW = sideBySide ? S(254) : W;
        const float canvasW = sideBySide ? W - panelW - gap : W;
        const float heading = S(47);
        const float inset = S(14), imageRadius = S(9), panelRadius = S(14);
        const Texture& image = *PreviewImage(d, g_ui.previewAfter);
        const float aspect = image ? (float)image.w / image.h : 16.0f / 9.0f;
        const float availableH = fmaxf(S(172), b.y - (a.y + (y - o.y) + heading) - S(18) - inset);
        const float screenW = fminf(fmaxf(0.0f, canvasW - inset * 2), availableH * aspect);
        const float offset = (canvasW - screenW) * .5f;
        const ImVec2 imageTop(x0 + offset, y + heading), imageBottom(imageTop.x + screenW, y + heading + screenW / aspect);
        const ImVec2 frameEnd(x0 + canvasW, imageBottom.y + inset);
        const bool showReference = g_ui.previewAfter && g_ui.previewSurface != 0;
        const char* imageTitle = showReference ? "X-Lite 22H2 reference VM" : g_ui.previewAfter ? "Wallpaper preview" :
                                 desktopCapture ? "Captured display" : "Current wallpaper";
        dl->AddRectFilled(ImVec2(x0, y), frameEnd, P.card, panelRadius);
        Text(dl, FSemi, 15, ImVec2(x0 + S(16), y + S(14)), P.text, imageTitle);
        if (image)
            dl->AddImageRounded(image.Ref(), imageTop, imageBottom, ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, imageRadius);
        else
        {
            const COLORREF color = GetSysColor(COLOR_BACKGROUND);
            dl->AddRectFilled(imageTop, imageBottom, IM_COL32(GetRValue(color), GetGValue(color), GetBValue(color), 255), imageRadius);
            Text(dl, FSemi, 15, ImVec2(imageTop.x + S(18), imageTop.y + S(18)), IM_COL32_WHITE,
                 showReference ? "Reference screenshot unavailable" : "No wallpaper image available");
        }
        dl->AddRect(ImVec2(x0, y), frameEnd, P.line2, panelRadius);

        const float panelX = sideBySide ? frameEnd.x + gap : x0;
        const float panelY = sideBySide ? y : frameEnd.y + gap;
        const float px = panelX + S(17), textW = panelW - S(50);
        float panelH = S(61);
        if (diff.empty())
            panelH += WrapHeight(FBody, 14, panelW - S(34), "Stage a Look tweak or select a wallpaper to see changes.") + S(12);
        else
            for (const auto& item : diff) panelH += WrapHeight(FBody, 13.5f, textW, item.c_str()) + S(11);
        panelH += S(10);

        dl->AddRectFilled(ImVec2(panelX, panelY), ImVec2(panelX + panelW, panelY + panelH), P.card, S(14));
        dl->AddRect(ImVec2(panelX, panelY), ImVec2(panelX + panelW, panelY + panelH), P.line, S(14));
        Text(dl, FSemi, 17, ImVec2(px, panelY + S(16)), P.text, "What changes");
        Hairline(dl, px, panelX + panelW - S(17), panelY + S(48), P.line);
        float itemY = panelY + S(59);
        if (diff.empty())
            TextWrap(dl, FBody, 14, ImVec2(px, itemY), panelW - S(34), P.dim, "Stage a Look tweak or select a wallpaper to see changes.");
        else
        {
            for (const auto& item : diff)
            {
                Dot(dl, ImVec2(px + S(3), itemY + S(9)), S(3), P.accent);
                itemY += TextWrap(dl, FBody, 13.5f, ImVec2(px + S(16), itemY), textW, P.dim, item.c_str()) + S(11);
            }
        }
        y = fmaxf(frameEnd.y, panelY + panelH) + S(20);
        const char* note = g_ui.previewAfter
            ? (showReference ? "Captured in the X-Lite VM. Your installed Windows build and shell tools determine the applied look."
                             : "Windows renders the Start menu, Explorer and right-click menus after you apply changes.")
            : captureFailed ? "This display could not be captured. You can try again." :
              desktopCapture ? "This is a snapshot of the display where XO was open. Refresh to capture it again." :
              "Capture the display to see your current taskbar, desktop icons and open windows.";
        y += TextWrap(dl, FBody, 13, ImVec2(x0, y), W, P.dim, note) + S(26);
        EndScroll(y - o.y);
    }
}
