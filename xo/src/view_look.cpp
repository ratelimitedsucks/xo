// X-Lite look: downloads, verifies, installs and configures the selected desktop tools.
#include "views.h"
#include "gfx.h"
#include "settings.h"
#include "sysinfo.h"
#include "ui.h"
#include "util.h"
#include <windows.h>
#include <shellapi.h>

using namespace ui;
using namespace xo;

namespace views
{
    static ImU32 StatusColor(look::Status s)
    {
        switch (s)
        {
        case look::Status::Configured:
        case look::Status::Installed: return P.accent;
        case look::Status::Conflict:  return P.warn;
        case look::Status::Foreign:   return P.dim;
        default:                      return P.mute;
        }
    }

    static int LookTweaksTodo(int* total = nullptr)
    {
        int todo = 0, n = 0;
        for (const Row& r : g_app.rows)
        {
            if (!(r.t->presets & P_LOOK) || r.t->tier == Tier::Destructive) continue;
            n++;
            if (r.state != State::Applied && r.state != State::NotPresent && r.state != State::NotApplicable) todo++;
        }
        if (total) *total = n;
        return todo;
    }

    static float AppearanceCard(ImDrawList* dl, float x, float y, float width)
    {
        const ImVec2 a(x, y), b(x + width, y + S(306));
        dl->AddRectFilled(a, b, P.card, S(20));
        dl->AddRect(a, b, P.line, S(20));

        const auto& assets = g_app.appearanceAssets;
        static Texture thumbnail;
        static bool loaded = false;
        if (!loaded && !assets.wallpaper.empty())
        {
            loaded = true;
            thumbnail = gfx::LoadImage(assets.wallpaper.c_str());
        }
        const bool showImage = thumbnail && width >= S(664);
        const float imageW = showImage ? fminf(width * .33f, S(360)) : 0;
        const float left = x + (showImage ? imageW + S(48) : S(23)), controls = b.x - left - S(24);
        if (showImage)
        {
            const ImVec2 start(x + S(17), y + S(17)), end(start.x + imageW, b.y - S(17));
            const float ratio = ((end.x - start.x) / (end.y - start.y)) / (float(thumbnail.w) / float(thumbnail.h));
            const ImVec2 uv(fmaxf(0, (1 - ratio) * 0.5f), fmaxf(0, (1 - 1 / ratio) * 0.5f));
            dl->AddImageRounded(thumbnail.Ref(), start, end, uv, ImVec2(1 - uv.x, 1 - uv.y), IM_COL32_WHITE, S(14));
            dl->AddRectFilled(ImVec2(start.x + S(12), end.y - S(40)), ImVec2(start.x + S(160), end.y - S(12)),
                              IM_COL32(17, 27, 62, 226), S(7));
            Text(dl, FSemi, 13, ImVec2(start.x + S(22), end.y - S(35)), IM_COL32_WHITE, "X-Lite wallpaper");
        }

        Text(dl, FDispBold, 24, ImVec2(left, y + S(21)), P.text, "Wallpaper and pointers");
        static const char* wallpapers[] = { "Keep wallpaper", "X-Lite wallpaper" };
        static const char* pointers[] = { "Keep pointer", "Windows Default", "Dark Elegant", "Dark Crystal" };
        Text(dl, FSemi, 14, ImVec2(left, y + S(66)), P.dim, "Wallpaper");
        const bool wallpaperChanged = Segmented("##wallpaper", ImVec2(left, y + S(91)), fminf(controls, S(378)), S(39), &g_ui.wallpaperChoice, wallpapers, 2);
        Text(dl, FSemi, 14, ImVec2(left, y + S(143)), P.dim, "Pointer scheme");
        const bool pointerChanged = Segmented("##pointers", ImVec2(left, y + S(168)), controls, S(39), &g_ui.pointerChoice, pointers, 4);
        if ((wallpaperChanged || pointerChanged) && !g_app.Busy()) g_app.appearanceResult = {};

        const bool running = g_app.job.kind == JobKind::Appearance;
        const auto pointer = static_cast<look::Pointer>(g_ui.pointerChoice);
        const bool wallpaper = g_ui.wallpaperChoice != 0;
        const bool missing = !g_app.demo &&
            ((wallpaper && assets.wallpaper.empty()) || (pointer == look::Pointer::DarkElegant && !assets.darkElegant) ||
             (pointer == look::Pointer::DarkCrystal && !assets.darkCrystal));
        const bool canApply = !g_app.Busy() && !missing && (g_app.demo || !Sys().otherAccount) &&
            (wallpaper || pointer != look::Pointer::Keep);
        const char* button = running ? "Applying appearance" : "Apply appearance";
        const float bw = ButtonW(button, GCheck) + S(8);
        if (Button("##applyappearance", ImVec2(left, y + S(221)), ImVec2(bw, S(36)), button, 1, canApply, GCheck))
            g_app.StartAppearance({wallpaper, pointer});

        std::string status;
        ImU32 color = P.dim;
        if (missing)
        {
            status = "Place the matching files in the appearance folder beside XO.exe.";
            color = P.warn;
        }
        else if (!g_app.demo && Sys().otherAccount) status = "Open XO as the signed-in desktop user.";
        else if (running)
            Indeterminate(dl, ImVec2(left + bw + S(14), y + S(239)), ImVec2(b.x - S(18), y + S(248)), P.accent, P.line2);
        else if (!g_app.appearanceResult.perTool.empty())
        {
            for (const auto& item : g_app.appearanceResult.perTool)
            {
                if (!status.empty()) status += "  |  ";
                status += item.first + " " + item.second;
            }
            color = g_app.appearanceResult.ok ? P.good : P.warn;
        }
        else status = "Applies to your desktop immediately.";
        if (!status.empty())
            TextWrap(dl, FBody, 12, ImVec2(left, y + S(265)), width - S(36), color, status.c_str());

        return b.y + S(18);
    }

    void LookPage(ImVec2 a, ImVec2 b)
    {
        ImVec2 o = BeginScroll("##look", a, ImVec2(b.x - a.x, b.y - a.y));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float padX = S(36);
        const float x0 = o.x + padX, W = b.x - a.x - padX * 2 - S(6);
        float y = o.y + S(30);
        y += PageTitle(dl, ImVec2(x0, y), "", "Appearance",
                       "Pick the X-Lite wallpaper, pointer scheme and desktop tools you want.", W) + S(17);
        static const char* sections[] = { "Wallpaper and pointers", "Desktop tools" };
        Segmented("##look-section", ImVec2(x0, y), S(398), S(43), &g_ui.lookSection, sections, 2);
        y += S(62);
        if (g_ui.lookSection == 0)
        {
            y = AppearanceCard(dl, x0, y, W);
            if (Button("##desktop-preview", ImVec2(x0, y + S(2)), ImVec2(ButtonW("Open desktop preview", GView), S(39)),
                       "Open desktop preview", 0, true, GView))
            {
                g_ui.previewAfter = true;
                g_ui.previewSurface = 0;
                Navigate(View::Preview);
            }
            EndScroll(y - o.y + S(76));
            return;
        }

        const bool elevated = g_app.demo || Sys().elevated;
        const bool running = g_app.job.kind == JobKind::Look;

        // ---- component cards ------------------------------------------------------------------------
        const int n = (int)look::Comp::Count + 1;
        const int columns = W >= S(795) ? 3 : W >= S(430) ? 2 : 1;
        const float gap = S(15), cw = (W - gap * (columns - 1)) / (float)columns, ch = S(210);
        auto card = [&](int i, const char* kicker, const char* name, const char* role, const std::string& meta, const char* status, ImU32 statusCol, bool* pick, bool pickable) {
            const ImVec2 ca(x0 + (cw + gap) * (i % columns), y + (ch + gap) * (i / columns));
            const ImVec2 cb(ca.x + cw, ca.y + ch);
            const bool on = pick && *pick && pickable;
            dl->AddRectFilled(ca, cb, P.card, S(16));
            dl->AddRect(ca, cb, on ? A(P.accent, 0.7f) : P.line, S(16), on ? Sf(1.5f) : 1.0f);
            const float px = ca.x + S(18), pw = cw - S(36);
            Caps(dl, ImVec2(px, ca.y + S(18)), P.faint, kicker, 10.0f);
            TextClip(dl, FDispSemi, 18.0f, ImVec2(px, ca.y + S(36)), pw, P.text, name);
            const float rh = TextWrap(dl, FBody, 12.5f, ImVec2(px, ca.y + S(66)), pw, P.mute, role);
            TextWrap(dl, FMono, 10.5f, ImVec2(px, ca.y + S(74) + rh), pw, P.faint, meta.c_str());
            const ImVec2 sq(px + S(4), cb.y - S(26));
            dl->AddRectFilled(ImVec2(sq.x - S(4), sq.y - S(4)), ImVec2(sq.x + S(3), sq.y + S(3)), statusCol, S(1.5f));
            TextClip(dl, FBody, 12.5f, ImVec2(px + S(14), cb.y - S(35)), pw - S(14), statusCol == P.mute ? P.mute : P.text, status);
            if (pick)
            {
                ImGui::PushID(i);
                if (Switch("##pick", ImVec2(cb.x - S(18) - SwitchSize().x, ca.y + S(16)), on, pickable && !running, false) && pickable) *pick = !*pick;
                Mark(std::string("lookpick:") + std::to_string(i));
                ImGui::PopID();
            }
        };
        {
            int total = 0;
            const int todo = LookTweaksTodo(&total);
            std::string st = todo ? Fmt("%d of %d to apply", todo, total) : std::string("All applied");
            card(0, "BUILT IN", "Look tweaks", "Dark mode, compact Explorer, X-Lite right-click menus and the classic Command Prompt palette.",
                 "XO's own registry tweaks, journaled for undo", st.c_str(), todo ? P.mute : P.accent, &g_app.lookTweaks, true);
        }
        for (int i = 0; i < (int)look::Comp::Count; i++)
        {
            const auto component = (look::Comp)i;
            const look::Package& p = look::Pkg(component);
            const look::CompState& s = g_app.lookState[i];
            const bool pickable = s.status == look::Status::NotInstalled || s.status == look::Status::Installed;
            std::string meta = std::string(p.version) + "  \xC2\xB7  " + p.license + "\n" + p.publisher;
            std::string st = look::UsesWindhawk(component) && s.status == look::Status::Installed
                ? "Windhawk ready, Explorer needs setup" : look::StatusLabel(s.status);
            if (!s.detail.empty()) st += " (" + s.detail + ")";
            const bool wasPicked = g_app.lookPick[i];
            const char* kicker = look::UsesWindhawk(component) ? "OPTIONAL · BETA" : "DOWNLOADED";
            card(i + 1, kicker, p.name, p.role, meta, st.c_str(), StatusColor(s.status), &g_app.lookPick[i], pickable);
            if (!wasPicked && g_app.lookPick[i])
            {
                if (component == look::Comp::StartAllBack)
                {
                    g_app.lookPick[(int)look::Comp::OpenShell] = false;
                    g_app.lookPick[(int)look::Comp::BlurMica] = false;
                }
                if (component == look::Comp::OpenShell || component == look::Comp::BlurMica)
                    g_app.lookPick[(int)look::Comp::StartAllBack] = false;
                if (component == look::Comp::BlurMica)
                    g_app.lookPick[(int)look::Comp::ExplorerMica] = false;
                if (component == look::Comp::ExplorerMica)
                    g_app.lookPick[(int)look::Comp::BlurMica] = false;
            }
        }
        const int rows = (n + columns - 1) / columns;
        y += ch * rows + gap * (rows - 1) + S(24);

        // ---- action ---------------------------------------------------------------------------------
        if (running)
        {
            const float h = S(120);
            dl->AddRectFilled(ImVec2(x0, y), ImVec2(x0 + W, y + h), P.card, S(6));
            dl->AddRect(ImVec2(x0, y), ImVec2(x0 + W, y + h), P.line, S(6), 1.0f);
            Caps(dl, ImVec2(x0 + S(24), y + S(20)), P.accent, "WORKING", 11.0f);
            TextClip(dl, FSemi, 15.0f, ImVec2(x0 + S(24), y + S(42)), W - S(200), P.text, g_app.lookPhase.c_str());
            if (g_app.lookProgress > 0) Bar(dl, ImVec2(x0 + S(24), y + S(80)), ImVec2(x0 + W - S(160), y + S(84)), Anim(Id("look-progress"), g_app.lookProgress, 14), P.accent, P.line2);
            else Indeterminate(dl, ImVec2(x0 + S(24), y + S(80)), ImVec2(x0 + W - S(160), y + S(84)), P.accent, P.line2);
            if (Button("##lookcancel", ImVec2(x0 + W - S(124), y + S(64)), ImVec2(S(100), S(34)), g_app.job.cancelling ? "Stopping" : "Cancel", 0, !g_app.job.cancelling)) g_app.Cancel();
            y += h + S(24);
        }
        else
        {
            int picked = g_app.lookTweaks && LookTweaksTodo() ? 1 : 0;
            for (int i = 0; i < (int)look::Comp::Count; i++)
                picked += g_app.lookPick[i] && (g_app.lookState[i].status == look::Status::NotInstalled || g_app.lookState[i].status == look::Status::Installed);
            int removable = 0;
            for (const auto& s : g_app.lookState) removable += s.byXO;
            const char* label = elevated ? "Set up the X-Lite look" : "Restart as admin to set up";
            const float bw = ButtonW(label, elevated ? GDownload : GShield) + S(20);
            if (Button("##lookgo", ImVec2(x0, y), ImVec2(bw, S(42)), label, 1, picked > 0 && !g_app.Busy(), elevated ? GDownload : GShield))
            {
                if (elevated) g_ui.dialog = Dialog::LookConsent;
                else RestartAsAdmin();
            }
            if (removable && elevated)
            {
                const float rw = ButtonW("Remove what XO installed");
                if (Button("##lookremove", ImVec2(x0 + bw + S(10), y), ImVec2(rw, S(42)), "Remove what XO installed", 3, !g_app.Busy())) g_app.StartLook(false);
            }
            Text(dl, FBody, 12.5f, ImVec2(x0, y + S(54)), P.faint,
                 picked ? "Nothing downloads until you confirm. Each file is checked against the author's published SHA-256 before it runs."
                        : "Everything selected is already in place.");
            y += S(88);
        }

        // ---- last result ------------------------------------------------------------------------------
        if (g_app.lookDone && !running)
        {
            Caps(dl, ImVec2(x0, y), g_app.lookOk ? P.accent : P.warn, g_app.lookWasRemove ? "REMOVED" : (g_app.lookOk ? "DONE" : "DONE WITH PROBLEMS"), 11.0f);
            y += S(24);
            for (const auto& r : g_app.lookResult)
            {
                const bool good = r.second == "ok" || r.second == "removed" || r.second == "already set up" || r.second.find("applied") != std::string::npos;
                (good ? CheckMark : CrossMark)(dl, ImVec2(x0 + S(6), y + S(9)), S(good ? 10 : 8), good ? P.accent : P.warn, 1.6f);
                Text(dl, FSemi, 13.0f, ImVec2(x0 + S(24), y), P.text, r.first.c_str());
                TextClip(dl, FBody, 12.5f, ImVec2(x0 + S(200), y + S(1)), W - S(200), good ? P.dim : P.warn, r.second.c_str());
                y += S(26);
            }
            y += S(16);
        }

        // ---- notes ---------------------------------------------------------------------------------
        Hairline(dl, x0, x0 + W, y, P.line);
        y += S(16);
        Caps(dl, ImVec2(x0, y), P.faint, "GOOD TO KNOW", 10.0f);
        y += S(22);
        const char* notes[] = {
            "Windows 11 uses StartAllBack for the X-Lite Start and Explorer settings. Windows 10 can use Open-Shell.",
            "StartAllBack is a commercial trial. You can use your existing license in StartAllBack.",
            "StartAllBack and the built-in Look tweaks preserve Windows taskbar alignment. The Activity page can undo the registry changes.",
        };
        for (const char* t : notes) y += TextWrap(dl, FBody, 12.5f, ImVec2(x0, y), W, P.mute, t) + S(8);
        if (Sys().build == 26100)
        {
            constexpr const char* label = "Classic Explorer toolbar guide";
            if (Button("##classic-explorer-guide", ImVec2(x0, y), ImVec2(ButtonW(label, GView), S(36)), label, 0, true, GView))
                ShellExecuteW(nullptr, L"open",
                              L"https://github.com/ratelimitedsucks/xo/blob/master/xo/docs/LOOK-TOOLS.md#classic-explorer-toolbar",
                              nullptr, nullptr, SW_SHOWNORMAL);
            y += S(44);
        }
        y += S(30);
        EndScroll(y - o.y);
    }

    // ---- consent dialog -------------------------------------------------------------------------------
    void LookConsent(ImVec2 a, ImVec2 b)
    {
        std::vector<int> picks;
        for (int i = 0; i < (int)look::Comp::Count; i++)
            if (g_app.lookPick[i] && (g_app.lookState[i].status == look::Status::NotInstalled || g_app.lookState[i].status == look::Status::Installed)) picks.push_back(i);
        const bool tweaks = g_app.lookTweaks && LookTweaksTodo() > 0;

        const float w = S(640), h = S(170) + S(70) * (float)picks.size() + (tweaks ? S(46) : 0) + S(80);
        ImGui::SetNextWindowPos(a);
        ImGui::SetNextWindowSize(ImVec2(b.x - a.x, b.y - a.y));
        ImGui::SetNextWindowFocus();
        ImGui::Begin("##modal", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(a, b, P.scrim);
        ImGui::SetCursorScreenPos(a);
        ImGui::SetNextItemAllowOverlap();
        ImGui::InvisibleButton("##scrim", ImVec2(b.x - a.x, b.y - a.y));
        const ImVec2 ca(floorf((a.x + b.x - w) * 0.5f), floorf((a.y + b.y - h) * 0.5f)), cb(ca.x + w, ca.y + h);
        dl->AddRectFilled(ca, cb, P.raised, S(8));
        dl->AddRect(ca, cb, P.line2, S(8), 1.0f);
        const float px = ca.x + S(28), pw = w - S(56);
        float y = ca.y + S(26);
        Caps(dl, ImVec2(px, y), P.accent, "ONE CLICK, THEN NOTHING", 11.0f);
        y += S(20);
        Text(dl, FDispSemi, 24.0f, ImVec2(px, y), P.text, "Set up the X-Lite look");
        y += S(40);
        y += TextWrap(dl, FBody, 13.0f, ImVec2(px, y), pw, P.dim,
                      "XO will download these from their authors, check each file's SHA-256, install silently, apply X-Lite's settings and restart Explorer once.") + S(14);
        if (tweaks)
        {
            CheckMark(dl, ImVec2(px + S(6), y + S(9)), S(10), P.accent, 1.6f);
            Text(dl, FSemi, 13.0f, ImVec2(px + S(24), y), P.text, "XO's look tweaks");
            Text(dl, FBody, 12.5f, ImVec2(px + S(24), y + S(19)), P.mute, Fmt("%d registry tweaks, recorded in the undo journal", LookTweaksTodo()).c_str());
            y += S(46);
        }
        for (int i : picks)
        {
            const look::Package& p = look::Pkg((look::Comp)i);
            dl->AddRectFilled(ImVec2(px + S(2), y + S(5)), ImVec2(px + S(10), y + S(13)), P.accent, S(1.5f));
            Text(dl, FSemi, 13.0f, ImVec2(px + S(24), y), P.text, Fmt("%s %s", p.name, p.version).c_str());
            std::string host = p.url;
            host = host.substr(8, host.find('/', 8) - 8);
            const bool haveWindhawk = look::UsesWindhawk(p.comp) && g_app.lookState[i].status == look::Status::Installed;
            const std::string download = haveWindhawk ? "Uses installed Windhawk" : Fmt("%.1f MB from %s", p.size / 1048576.0, host.c_str());
            TextR(dl, FMono, 11.0f, ImVec2(px + pw, y + S(2)), P.faint, download.c_str());
            TextClip(dl, FBody, 12.5f, ImVec2(px + S(24), y + S(19)), pw - S(24), P.mute, p.role);
            TextClip(dl, FBody, 11.5f, ImVec2(px + S(24), y + S(38)), pw - S(24), P.faint, (std::string(p.credit) + "  License: " + p.license).c_str());
            y += S(70);
        }
        const float by = cb.y - S(28) - S(40);
        const float gw = ButtonW("Install and apply", GDownload) + S(16);
        if (Button("##go", ImVec2(px + pw - gw, by), ImVec2(gw, S(40)), "Install and apply", 1, !g_app.Busy(), GDownload))
        {
            g_ui.dialog = Dialog::None;
            g_app.StartLook(true);
        }
        if (Button("##cancel", ImVec2(px + pw - gw - S(98), by), ImVec2(S(90), S(40)), "Cancel", 3)) g_ui.dialog = Dialog::None;
        ImGui::End();
    }
}
