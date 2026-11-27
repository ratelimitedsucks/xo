// X-Lite look: one click downloads, verifies, installs and configures the free tools behind X-Lite's desktop.
#include "views.h"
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

    void LookPage(ImVec2 a, ImVec2 b)
    {
        ImVec2 o = BeginScroll("##look", a, ImVec2(b.x - a.x, b.y - a.y));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float padX = S(36);
        const float x0 = o.x + padX, W = b.x - a.x - padX * 2 - S(6);
        float y = o.y + S(30);
        y += PageTitle(dl, ImVec2(x0, y), "X-LITE LOOK", "The desktop, not just the settings",
                       "X-Lite's frosted Explorer, classic dark Start menu and instant search come from free third-party tools. XO fetches the "
                       "verified releases from their authors, installs them silently and sets them up exactly like the image. One click; removable any time.",
                       std::min(W, S(760))) + S(20);

        const bool elevated = g_app.demo || Sys().elevated;
        const bool running = g_app.job.kind == JobKind::Look;

        // ---- component cards ------------------------------------------------------------------------
        const int n = (int)look::Comp::Count + 1;
        const float gap = S(12), cw = (W - gap * (n - 1)) / (float)n, ch = S(210);
        auto card = [&](int i, const char* kicker, const char* name, const char* role, const std::string& meta, const char* status, ImU32 statusCol, bool* pick, bool pickable) {
            const ImVec2 ca(x0 + (cw + gap) * (float)i, y), cb(ca.x + cw, y + ch);
            const bool on = pick && *pick && pickable;
            dl->AddRectFilled(ca, cb, P.card, S(6));
            dl->AddRect(ca, cb, on ? A(P.accent, 0.7f) : P.line, S(6), on ? Sf(1.5f) : 1.0f);
            const float px = ca.x + S(18), pw = cw - S(36);
            Caps(dl, ImVec2(px, ca.y + S(18)), P.faint, kicker, 10.0f);
            Text(dl, FDispSemi, 18.0f, ImVec2(px, ca.y + S(36)), P.text, name);
            const float rh = TextWrap(dl, FBody, 12.5f, ImVec2(px, ca.y + S(66)), pw, P.mute, role);
            TextWrap(dl, FMono, 10.5f, ImVec2(px, ca.y + S(74) + rh), pw, P.faint, meta.c_str());
            const ImVec2 sq(px + S(4), cb.y - S(26));
            dl->AddRectFilled(ImVec2(sq.x - S(4), sq.y - S(4)), ImVec2(sq.x + S(3), sq.y + S(3)), statusCol, S(1.5f));
            Text(dl, FBody, 12.5f, ImVec2(px + S(14), cb.y - S(35)), statusCol == P.mute ? P.mute : P.text, status);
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
            card(0, "BUILT IN", "Look tweaks", "Taskbar on the left, dark mode, seconds on the clock, X-Lite's Explorer and right-click menu.",
                 "XO's own registry tweaks, journaled for undo", st.c_str(), todo ? P.mute : P.accent, &g_app.lookTweaks, true);
        }
        for (int i = 0; i < (int)look::Comp::Count; i++)
        {
            const look::Package& p = look::Pkg((look::Comp)i);
            const look::CompState& s = g_app.lookState[i];
            const bool pickable = s.status == look::Status::NotInstalled || s.status == look::Status::Installed;
            std::string meta = std::string(p.version) + "  \xC2\xB7  " + p.license + "\n" + p.publisher;
            std::string st = look::StatusLabel(s.status);
            if (!s.detail.empty()) st += " (" + s.detail + ")";
            card(i + 1, "DOWNLOADED", p.name, p.role, meta, st.c_str(), StatusColor(s.status), &g_app.lookPick[i], pickable);
        }
        y += ch + S(24);

        // ---- action ---------------------------------------------------------------------------------
        if (running)
        {
            const float h = S(120);
            dl->AddRectFilled(ImVec2(x0, y), ImVec2(x0 + W, y + h), P.card, S(6));
            dl->AddRect(ImVec2(x0, y), ImVec2(x0 + W, y + h), P.line, S(6), 1.0f);
            Caps(dl, ImVec2(x0 + S(24), y + S(20)), P.accent, "WORKING", 11.0f);
            TextClip(dl, FSemi, 15.0f, ImVec2(x0 + S(24), y + S(42)), W - S(200), P.text, g_app.lookPhase.c_str());
            if (g_app.lookProgress > 0) Bar(dl, ImVec2(x0 + S(24), y + S(80)), ImVec2(x0 + W - S(160), y + S(84)), g_app.lookProgress, P.accent, P.line2);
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
            "Credits: ExplorerBlurMica by Maplespe (LGPL-3.0), Open-Shell (MIT), Everything by voidtools. XO never bundles their files; it downloads the official releases.",
            "If File Explorer ever misbehaves after the frosted look is on, hold Esc while Explorer starts to skip the extension, then remove it here.",
            "Open-Shell puts its Start button on the left, so XO moves the taskbar left too (as X-Lite does). StartAllBack, ExplorerPatcher or Start11 already installed: Open-Shell is skipped.",
            "A translucent taskbar (Windhawk) is not included yet: its unattended mod install is only in a pre-release. It will follow once tested on 25H2.",
        };
        for (const char* t : notes) y += TextWrap(dl, FBody, 12.5f, ImVec2(x0, y), W, P.mute, t) + S(8);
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
            TextR(dl, FMono, 11.0f, ImVec2(px + pw, y + S(2)), P.faint, Fmt("%.1f MB from %s", p.size / 1048576.0, host.c_str()).c_str());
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
