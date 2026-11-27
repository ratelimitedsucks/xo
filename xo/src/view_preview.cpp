// Desktop preview: a Windows desktop mock driven by the registry values that applied (Now) or
// applied + staged (After) tweaks write. Derived from the values themselves, not tweak ids, so any
// tweak that sets e.g. TaskbarAl=0 moves the taskbar left.
#include "views.h"
#include "ui.h"
#include "sysinfo.h"
#include "util.h"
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
        bool thisPcIcon = false;
        std::vector<std::string> extras;    // added desktop context-menu entries
    };

    static Desk Compute(bool after)
    {
        // effective value per lower(key)|name from every tweak that is (or will be) on
        std::map<std::string, std::string> v;
        Desk d;
        d.win11 = g_app.demo || Sys().win11;
        for (const Row& r : g_app.rows)
        {
            if (r.state == State::NotApplicable) continue;
            const bool on = after ? g_app.SwitchOn(r) : (r.state == State::Applied || r.state == State::NotPresent);
            if (!on) continue;
            const Tweak& t = *r.t;
            for (const Action& a : t.apply)
            {
                if (a.op == Op::RegSet)
                {
                    std::string k = Lower(a.key) + "|" + Lower(a.name);
                    v[k] = a.type == RegType::Dword ? std::to_string((uint32_t)a.num) : a.str;
                    if (t.cat == Category::ContextMenu && Lower(a.key).find("desktopbackground\\shell") != std::string::npos && a.name.empty())
                    {
                        bool dup = false;
                        for (auto& e : d.extras) dup |= e == a.str;
                        if (!dup && !a.str.empty() && a.str.size() < 40 && Lower(a.key).find("\\command") == std::string::npos) d.extras.push_back(a.str);
                    }
                }
                if (a.op == Op::AppxRemove)
                {
                    std::string n = Lower(a.key);
                    if (n == "microsoft.windowsstore") d.store = false;
                    else d.removedApps.insert(n);
                }
                if ((a.op == Op::Cmd || a.op == Op::PowerShell) && Lower(t.id).find("edge") != std::string::npos && Lower(t.id).find("remove") != std::string::npos) d.edge = false;
            }
            if (Lower(t.id).find("edge") != std::string::npos && (Lower(t.id).find("remove") != std::string::npos || Lower(t.id).find("uninstall") != std::string::npos)) d.edge = false;
        }
        auto get = [&](const char* key, const char* name, const char* def) {
            auto it = v.find(Lower(std::string(key)) + "|" + Lower(std::string(name)));
            return it == v.end() ? std::string(def) : it->second;
        };
        const char* ADV = "software\\microsoft\\windows\\currentversion\\explorer\\advanced";
        const char* PERS = "software\\microsoft\\windows\\currentversion\\themes\\personalize";
        d.taskbarLeft = !d.win11 || get(ADV, "TaskbarAl", "1") == "0";
        d.search = atoi(get("software\\microsoft\\windows\\currentversion\\search", "SearchboxTaskbarMode", "2").c_str());
        d.taskView = get(ADV, "ShowTaskViewButton", "1") != "0";
        d.widgets = d.win11
            ? get(ADV, "TaskbarDa", "1") != "0" && get("software\\policies\\microsoft\\dsh", "AllowNewsAndInterests", "1") != "0"
            : get("software\\microsoft\\windows\\currentversion\\feeds", "ShellFeedsTaskbarViewMode", "0") != "2";
        if (d.win11 && d.removedApps.count("microsoftwindows.client.webexperience")) d.widgets = false;
        d.cortana = !d.win11 && get(ADV, "ShowCortanaButton", "1") != "0";
        d.copilot = d.win11 && get(ADV, "ShowCopilotButton", "1") != "0" && get("software\\policies\\microsoft\\windows\\windowscopilot", "TurnOffWindowsCopilot", "0") != "1";
        d.seconds = get(ADV, "ShowSecondsInSystemClock", "0") == "1";
        d.recommended = d.win11 && get("software\\microsoft\\windows\\currentversion\\explorer", "ShowRecommendations", "1") != "0" &&
                        get(ADV, "Start_IrisRecommendations", "1") != "0" && get(ADV, "Start_TrackDocs", "1") != "0" &&
                        get("software\\policies\\microsoft\\windows\\explorer", "HideRecommendedSection", "0") != "1" &&
                        get("software\\microsoft\\policymanager\\current\\device\\start", "HideRecommendedSection", "0") != "1";
        d.webSearch = get("software\\microsoft\\windows\\currentversion\\search", "BingSearchEnabled", "1") != "0" &&
                      get("software\\policies\\microsoft\\windows\\explorer", "DisableSearchBoxSuggestions", "0") != "1";
        d.extensions = get(ADV, "HideFileExt", "1") == "0";
        d.hidden = get(ADV, "Hidden", "2") == "1";
        d.thisPC = get(ADV, "LaunchTo", "2") == "1";
        d.compact = get(ADV, "UseCompactMode", "0") == "1";
        d.dark = get(PERS, "AppsUseLightTheme", "1") == "0" || get(PERS, "SystemUsesLightTheme", "1") == "0";
        d.transparency = get(PERS, "EnableTransparency", "1") != "0";
        d.classicMenu = !d.win11 || v.count("software\\classes\\clsid\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}\\inprocserver32|") != 0;
        d.thisPcIcon = get("software\\microsoft\\windows\\currentversion\\explorer\\hidedesktopicons\\newstartpanel", "{20D04FE0-3AEA-1069-A2D8-08002B30309D}", "1") == "0";
        if (d.search < 0 || d.search > 3) d.search = 2;
        return d;
    }

    // ---- mock drawing -------------------------------------------------------------------------------
    struct Mock
    {
        ImDrawList* dl;
        ImVec2 o;
        float k;    // pixels per virtual unit (virtual screen 1440 x 800)
        ImVec2 P2(float x, float y) const { return ImVec2(o.x + x * k, o.y + y * k); }
        void Rect(float x, float y, float w, float h, ImU32 c, float r = 0) const { dl->AddRectFilled(P2(x, y), P2(x + w, y + h), c, r * k); }
        void Frame(float x, float y, float w, float h, ImU32 c, float r = 0) const { dl->AddRect(P2(x, y), P2(x + w, y + h), c, r * k, 1.0f); }
        void Txt(float x, float y, float size, ImU32 c, const char* t, int f = FBody) const { dl->AddText(Font(f), size * k, P2(x, y), c, t); }
    };

    static void DrawDesk(const Mock& m, const Desk& d)
    {
        // palette of the mocked Windows (independent of XO's theme)
        const ImU32 sur = d.dark ? IM_COL32(32, 32, 36, d.transparency ? 236 : 255) : IM_COL32(243, 243, 246, d.transparency ? 236 : 255);
        const ImU32 sur2 = d.dark ? IM_COL32(44, 44, 50, 255) : IM_COL32(255, 255, 255, 255);
        const ImU32 ink = d.dark ? IM_COL32(240, 240, 244, 255) : IM_COL32(24, 24, 28, 255);
        const ImU32 ink2 = d.dark ? IM_COL32(170, 170, 178, 255) : IM_COL32(96, 96, 104, 255);
        const ImU32 edge = d.dark ? IM_COL32(60, 60, 66, 255) : IM_COL32(214, 214, 220, 255);
        const ImU32 blue = IM_COL32(0, 120, 212, 255);
        const char* home = d.win11 ? "Home" : "Quick access";

        // wallpaper (Windows 11 "bloom"-ish)
        m.dl->AddRectFilledMultiColor(m.P2(0, 0), m.P2(1440, 800), d.dark ? IM_COL32(10, 18, 40, 255) : IM_COL32(170, 200, 240, 255),
                                      d.dark ? IM_COL32(16, 22, 52, 255) : IM_COL32(200, 220, 248, 255),
                                      d.dark ? IM_COL32(6, 10, 24, 255) : IM_COL32(150, 180, 230, 255),
                                      d.dark ? IM_COL32(8, 12, 30, 255) : IM_COL32(120, 160, 220, 255));
        for (int i = 0; i < 4; i++)
            m.dl->AddCircleFilled(m.P2(1060 - i * 30.0f, 420 + i * 10.0f), (260 - i * 50.0f) * m.k, d.dark ? IM_COL32(40, 80, 200, 22) : IM_COL32(255, 255, 255, 40), 64);

        // desktop icons
        auto deskIcon = [&](float y, const char* label, ImU32 c) {
            m.Rect(34, y, 34, 30, c, 4);
            m.dl->AddText(Font(FBody), 11.5f * m.k, m.P2(20, y + 36), IM_COL32(255, 255, 255, 230), label);
        };
        deskIcon(24, "Recycle Bin", IM_COL32(200, 214, 230, 255));
        if (d.thisPcIcon) deskIcon(96, "This PC", IM_COL32(120, 180, 240, 255));

        // Explorer window
        {
            const float x = 1000, y = 28, w = 420, h = 400;
            m.Rect(x + 6, y + 10, w, h, IM_COL32(0, 0, 0, 50), 10);
            m.Rect(x, y, w, h, sur2, 8);
            m.Frame(x, y, w, h, edge, 8);
            m.Rect(x, y, w, 40, sur, 8);
            m.Rect(x + 10, y + 8, 170, 32, sur2, 6);
            m.Txt(x + 22, y + 16, 12.5f, ink, d.thisPC ? "This PC" : home);
            m.Txt(x + w - 90, y + 12, 13, ink2, "\xE2\x80\x94    \xE2\x96\xA1    \xE2\x9C\x95");
            // command bar
            const float cb = y + 40;
            m.Rect(x, cb, w, 44, sur2);
            const char* cmds[] = { "New", "Cut", "Copy", "Paste", "Sort", "View" };
            float cx = x + 16;
            for (const char* c : cmds) { m.Txt(cx, cb + 15, 12, ink2, c); cx += 66; }
            m.dl->AddLine(m.P2(x, cb + 44), m.P2(x + w, cb + 44), edge);
            // address
            m.Rect(x + 12, cb + 52, w - 24, 26, d.dark ? IM_COL32(38, 38, 44, 255) : IM_COL32(246, 246, 248, 255), 4);
            m.Txt(x + 22, cb + 57, 12, ink2, d.thisPC ? "This PC  >  Local Disk (C:)" : home);
            // nav pane
            const float ny = cb + 90;
            const char* nav[] = { home, d.win11 ? "Gallery" : "OneDrive", "Desktop", "Downloads", "Documents", "Pictures", "This PC", "Network" };
            for (int i = 0; i < 8; i++)
            {
                const bool sel = d.thisPC ? i == 6 : i == 0;
                if (sel) m.Rect(x + 8, ny + i * 28.0f - 4, 112, 26, d.dark ? IM_COL32(255, 255, 255, 18) : IM_COL32(0, 0, 0, 12), 4);
                m.Txt(x + 22, ny + i * 28.0f, 12.5f, sel ? ink : ink2, nav[i]);
            }
            m.dl->AddLine(m.P2(x + 128, ny - 8), m.P2(x + 128, y + h - 10), edge);
            // files
            struct F { const char* n; const char* e; bool hid; ImU32 c; } files[] = {
                { "Project notes", ".docx", false, IM_COL32(60, 130, 220, 255) }, { "Budget 2026", ".xlsx", false, IM_COL32(40, 160, 90, 255) },
                { "desktop", ".ini", true, IM_COL32(150, 150, 160, 255) }, { "Holiday", ".jpg", false, IM_COL32(230, 150, 60, 255) },
                { "setup", ".exe", false, IM_COL32(120, 120, 200, 255) }, { "$Recycle.Bin", "", true, IM_COL32(150, 150, 160, 255) },
                { "readme", ".txt", false, IM_COL32(150, 150, 160, 255) }, { "Thumbs", ".db", true, IM_COL32(150, 150, 160, 255) },
            };
            const float rh = d.compact ? 24.0f : 32.0f;
            float fy = ny - 4;
            for (const F& f : files)
            {
                if (f.hid && !d.hidden) continue;
                if (fy > y + h - 30) break;
                const ImU32 tc = f.hid ? ink2 : ink;
                m.Rect(x + 140, fy + rh * 0.5f - 7, 14, 14, f.hid ? (f.c & 0x60FFFFFF) : f.c, 2);
                std::string nm = std::string(f.n) + (d.extensions ? f.e : "");
                m.Txt(x + 162, fy + rh * 0.5f - 8, 12.5f, f.hid ? (tc & 0x90FFFFFF) : tc, nm.c_str());
                m.Txt(x + 330, fy + rh * 0.5f - 8, 11, ink2, "11/24/26");
                fy += rh;
            }
        }

        // Start menu
        const float tbH = 48;
        float sx = d.taskbarLeft ? 12.0f : 460.0f;
        {
            const float w = 520.0f, h = 600.0f, y = 800.0f - tbH - 12.0f - h;
            m.Rect(sx + 4, y + 8, w, h, IM_COL32(0, 0, 0, 60), 10);
            m.Rect(sx, y, w, h, sur, d.win11 ? 8.0f : 0.0f);
            m.Frame(sx, y, w, h, edge, d.win11 ? 8.0f : 0.0f);
            m.Rect(sx + 30, y + 24, w - 60, 34, d.dark ? IM_COL32(28, 28, 32, 255) : IM_COL32(255, 255, 255, 255), 17);
            m.Txt(sx + 54, y + 33, 12.5f, ink2, d.webSearch ? "Search for apps, settings, and the web" : "Search for apps, settings, and documents");
            m.Txt(sx + 44, y + 78, 13, ink, d.win11 ? "Pinned" : "Tiles", FSemi);
            static const ImU32 cols[] = { IM_COL32(0, 120, 212, 255), IM_COL32(90, 90, 210, 255), IM_COL32(16, 137, 62, 255), IM_COL32(232, 72, 85, 255),
                                          IM_COL32(255, 185, 0, 255), IM_COL32(0, 153, 188, 255), IM_COL32(136, 23, 152, 255), IM_COL32(202, 80, 16, 255) };
            const char* names[] = { "Edge", "Word", "Excel", "Store", "Photos", "Settings", "Clipchamp", "Solitaire", "Xbox", "Spotify", "Calculator", "Notepad",
                                    "To Do", "News", "Clock", "Paint", "Terminal", "Copilot" };
            static const std::map<std::string, std::string> packages = {
                { "Calculator", "microsoft.windowscalculator" }, { "Clipchamp", "clipchamp.clipchamp" },
                { "Clock", "microsoft.windowsalarms" }, { "News", "microsoft.bingnews" },
                { "Notepad", "microsoft.windowsnotepad" }, { "Paint", "microsoft.paint" },
                { "Photos", "microsoft.windows.photos" }, { "Solitaire", "microsoft.microsoftsolitairecollection" },
                { "Terminal", "microsoft.windowsterminal" }, { "To Do", "microsoft.todos" },
                { "Xbox", "microsoft.gamingapp" },
            };
            int shown = 0;
            const int maxIcons = d.recommended ? 12 : 18;
            for (int i = 0; i < 18 && shown < maxIcons; i++)
            {
                const std::string nm = names[i];
                if (!d.edge && nm == "Edge") continue;
                if (!d.store && nm == "Store") continue;
                auto package = packages.find(nm);
                if (package != packages.end() && d.removedApps.count(package->second)) continue;
                const int c = shown % 6, r = shown / 6;
                const float ix = sx + 30 + c * 78.0f, iy = y + 108 + r * 84.0f;
                m.Rect(ix + 18, iy, d.win11 ? 34.0f : 48.0f, 34, cols[i % 8], d.win11 ? 7.0f : 0.0f);
                m.Txt(ix + 35 - Measure(FBody, 11.0f, names[i]).x / scale * 0.5f, iy + 42, 11, ink2, names[i]);
                shown++;
            }
            if (d.recommended)
            {
                const float ry = y + 300;
                m.Txt(sx + 44, ry, 13, ink, "Recommended", FSemi);
                const char* rec[] = { "Get started  \xC2\xB7  Welcome to Windows", "Budget 2026.xlsx  \xC2\xB7  Recently opened", "Try Microsoft 365  \xC2\xB7  Promoted", "Holiday.jpg  \xC2\xB7  Yesterday" };
                for (int i = 0; i < 4; i++)
                {
                    const float rx = sx + 44 + (i % 2) * 230.0f, rry = ry + 34 + (i / 2) * 56.0f;
                    m.Rect(rx, rry, 30, 30, IM_COL32(120, 140, 170, 200), 5);
                    m.Txt(rx + 42, rry + 7, 11.5f, ink2, rec[i]);
                }
            }
            m.dl->AddLine(m.P2(sx, y + h - 60), m.P2(sx + w, y + h - 60), edge);
            m.dl->AddCircleFilled(m.P2(sx + 60, y + h - 30), 14 * m.k, IM_COL32(120, 140, 170, 255), 24);
            m.Txt(sx + 84, y + h - 38, 12.5f, ink, "Admin");
        }

        // Context menu
        {
            const float x = d.taskbarLeft ? 570.0f : 150.0f, y = 120.0f;
            std::vector<std::string> items;
            if (d.classicMenu) items = { "View", "Sort by", "Refresh", "", "Paste", "Paste shortcut", "Undo Rename", "", "New", "", "Display settings", "Personalize" };
            else items = { "View", "Sort by", "Refresh", "", "New", "", "Display settings", "Personalize", "", "Show more options" };
            if (!d.extras.empty())
            {
                items.push_back("");
                for (auto& e : d.extras) items.push_back(e);
            }
            float h = 12;
            for (auto& it : items) h += it.empty() ? 9.0f : 28.0f;
            const float w = d.classicMenu ? 230.0f : 250.0f;
            m.Rect(x + 3, y + 6, w, h, IM_COL32(0, 0, 0, 60), 8);
            m.Rect(x, y, w, h, d.classicMenu ? sur2 : sur, d.classicMenu ? 2.0f : 8.0f);
            m.Frame(x, y, w, h, edge, d.classicMenu ? 2.0f : 8.0f);
            float iy = y + 6;
            const size_t firstExtra = items.size() - d.extras.size();
            for (size_t i = 0; i < items.size(); i++)
            {
                if (items[i].empty()) { m.dl->AddLine(m.P2(x + 8, iy + 4), m.P2(x + w - 8, iy + 4), edge); iy += 9; continue; }
                const bool extra = !d.extras.empty() && i >= firstExtra;
                if (!d.classicMenu) m.Rect(x + 14, iy + 7, 14, 14, extra ? (blue & 0xA0FFFFFF) : (ink2 & 0x50FFFFFF), 3);
                m.Txt(x + (d.classicMenu ? 28 : 40), iy + 6, 12.5f, extra ? blue : ink, items[i].c_str());
                iy += 28;
            }
        }

        // Taskbar
        {
            const float y = 800 - tbH;
            m.Rect(0, y, 1440, tbH, d.dark ? IM_COL32(28, 28, 32, d.transparency ? 230 : 255) : IM_COL32(238, 238, 242, d.transparency ? 230 : 255));
            m.dl->AddLine(m.P2(0, y), m.P2(1440, y), edge);
            std::vector<int> icons;    // 0 start 1 search-icon 2 searchbox 3 taskview 4 cortana 5 copilot 6+ apps
            icons.push_back(0);
            if (d.search == 1) icons.push_back(1);
            if (d.search >= 2) icons.push_back(2);
            if (d.cortana) icons.push_back(4);
            if (d.taskView) icons.push_back(3);
            if (d.copilot) icons.push_back(5);
            icons.push_back(6);                  // explorer
            if (d.edge) icons.push_back(7);
            if (d.store) icons.push_back(8);
            icons.push_back(9);                  // settings
            float total = 0;
            for (int i : icons) total += i == 2 ? 170.0f : 44.0f;
            float x = d.taskbarLeft ? 12 : 720 - total * 0.5f;
            if (d.widgets && !d.taskbarLeft)
            {
                m.Rect(14, y + 12, 24, 24, IM_COL32(255, 196, 0, 255), 12);
                m.Txt(46, y + 9, 12, ink, "21\xC2\xB0" "C");
                m.Txt(46, y + 25, 10.5f, ink2, "Cloudy");
            }
            for (int i : icons)
            {
                const float cx = x + 22, cy = y + tbH * 0.5f;
                switch (i)
                {
                case 0:
                    for (int q = 0; q < 4; q++) m.Rect(cx - 9 + (q % 2) * 10.0f, cy - 9 + (q / 2) * 10.0f, 8.5f, 8.5f, blue, 1);
                    break;
                case 1: m.dl->AddCircle(m.P2(cx - 2, cy - 2), 6 * m.k, ink, 16, 1.6f); break;
                case 2:
                    m.Rect(x + 4, cy - 16, 162, 32, d.dark ? IM_COL32(48, 48, 54, 255) : IM_COL32(255, 255, 255, 255), 16);
                    m.dl->AddCircle(m.P2(x + 24, cy - 1), 5 * m.k, ink2, 16, 1.4f);
                    m.Txt(x + 38, cy - 8, 12, ink2, "Search");
                    break;
                case 3: m.Frame(cx - 9, cy - 7, 18, 14, ink, 2); break;
                case 4: m.dl->AddCircle(m.P2(cx, cy), 8 * m.k, ink, 20, 1.6f); break;
                case 5: m.Rect(cx - 9, cy - 9, 18, 18, IM_COL32(90, 140, 255, 255), 6); break;
                default:
                {
                    static const ImU32 appc[] = { IM_COL32(255, 196, 0, 255), IM_COL32(0, 120, 212, 255), IM_COL32(50, 50, 60, 255), IM_COL32(120, 120, 130, 255) };
                    m.Rect(cx - 11, cy - 11, 22, 22, appc[(i - 6) % 4], 4);
                    break;
                }
                }
                x += i == 2 ? 170.0f : 44.0f;
            }
            if (d.widgets && d.taskbarLeft)
            {
                const float weatherX = d.win11 ? x + 10 : 1220.0f;
                m.Rect(weatherX, y + 12, 24, 24, IM_COL32(255, 196, 0, 255), 12);
                if (!d.win11) m.Txt(weatherX + 30, y + 15, 12, ink, "21\xC2\xB0" "C");
            }
            m.Txt(1440 - 110, y + 9, 11.5f, ink, d.seconds ? "14:02:37" : "14:02");
            m.Txt(1440 - 110, y + 25, 11, ink2, "11/24/2026");
            m.Txt(1440 - 180, y + 15, 12, ink2, "^");
            m.Rect(1440 - 156, y + 18, 12, 12, ink2, 2);
        }
    }

    void Preview(ImVec2 a, ImVec2 b)
    {
        ImVec2 o = BeginScroll("##preview", a, ImVec2(b.x - a.x, b.y - a.y));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float padX = S(36);
        const float x0 = o.x + padX, W = b.x - a.x - padX * 2 - S(6);
        float y = o.y + S(30);
        y += PageTitle(dl, ImVec2(x0, y), "DESKTOP PREVIEW", "What it will look like",
                       "Preview the desktop settings in XO. Now shows applied tweaks. After changes also shows staged tweaks.",
                       std::min(W - S(260), S(720))) + S(8);
        static const char* modes[] = { "Now", "After changes" };
        int mode = g_ui.previewAfter ? 1 : 0;
        if (Segmented("##pmode", ImVec2(x0 + W - S(240), o.y + S(56)), S(240), S(32), &mode, modes, 2)) g_ui.previewAfter = mode == 1;

        const Desk now = Compute(false), after = Compute(true);
        const Desk& d = g_ui.previewAfter ? after : now;
        const float k = W / 1440.0f;
        Mock m{ dl, ImVec2(x0, y), k };
        dl->PushClipRect(ImVec2(x0, y), ImVec2(x0 + W, y + 800 * k), true);
        DrawDesk(m, d);
        dl->PopClipRect();
        dl->AddRect(ImVec2(x0, y), ImVec2(x0 + W, y + 800 * k), P.line2, S(6), 1.0f);
        y += 800 * k + S(26);

        // differences
        std::vector<std::string> diff;
        auto chk = [&](bool x, bool yv, const char* on, const char* off) { if (x != yv) diff.push_back(yv ? on : off); };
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
        if (now.removedApps != after.removedApps) diff.push_back("Inbox app selection changed");
        if (after.extras.size() != now.extras.size()) diff.push_back(Fmt("%d desktop menu entries added", (int)after.extras.size() - (int)now.extras.size()));

        Caps(dl, ImVec2(x0, y), P.mute, diff.empty() ? "NO VISIBLE DIFFERENCE STAGED" : "STAGED VISIBLE CHANGES", 11.0f);
        y += S(26);
        float cx = x0;
        for (const std::string& s : diff)
        {
            const float w = Measure(FBody, 12.5f, s.c_str()).x + S(22);
            if (cx + w > x0 + W) { cx = x0; y += S(34); }
            dl->AddRectFilled(ImVec2(cx, y), ImVec2(cx + w, y + S(28)), P.accentSoft, S(4));
            Text(dl, FBody, 12.5f, ImVec2(cx + S(11), y + S(5)), P.text, s.c_str());
            cx += w + S(8);
        }
        y += S(60);
        TextWrap(dl, FBody, 12.0f, ImVec2(x0, y - S(14)), W, P.faint,
                 "A schematic, not a screenshot. Real captures from a Windows 11 25H2 PC appear in each tweak's details when a previews\\<tweak-id>.png file sits next to XO.exe.");
        y += S(40);
        EndScroll(y - o.y);
    }
}
