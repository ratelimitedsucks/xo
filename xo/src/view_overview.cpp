// Dashboard for scans, presets, and quick access to the desktop tools.
#include "views.h"
#include "sysinfo.h"
#include "ui.h"
#include "util.h"

using namespace ui;
using namespace xo;

namespace views
{
    static void Surface(ImDrawList* dl, ImVec2 a, ImVec2 b, float hover = 0)
    {
        dl->AddRectFilled(a, b, Mix(P.card, P.cardHi, hover), S(15));
        dl->AddRect(a, b, Mix(P.line, P.line2, hover), S(15));
    }

    void Overview(ImVec2 a, ImVec2 b)
    {
        const ImVec2 origin = BeginScroll("##overview", a, ImVec2(b.x - a.x, b.y - a.y));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float x = origin.x + S(32), width = b.x - a.x - S(72), gap = S(16);
        float y = origin.y + S(29);
        const float heroH = S(226);
        const ImVec2 hero(x, y), heroEnd(x + width, y + heroH);
        const bool scanning = g_app.job.kind == JobKind::Scan;
        const ImU32 heroBg = P.light ? IM_COL32(32, 47, 152, 255) : Mix(P.panel, P.accent, .25f);
        const ImU32 heroInk = IM_COL32(255, 255, 255, 255);
        dl->AddRectFilled(hero, heroEnd, heroBg, S(22));
        const float metricW = fminf(width * .36f, S(370));
        const ImVec2 metricStart(heroEnd.x - metricW - S(19), hero.y + S(18));
        const ImVec2 metricEnd(heroEnd.x - S(19), heroEnd.y - S(18));
        dl->AddRectFilled(metricStart, metricEnd, A(heroInk, .12f), S(16));
        dl->AddRect(metricStart, metricEnd, A(heroInk, .28f), S(16));
        const float hx = hero.x + S(30), titleW = metricStart.x - hx - S(20);
        TextClip(dl, FDispBold, width > S(820) ? 45.f : 31.f, ImVec2(hx, y + S(25)), titleW, heroInk, "Make Windows yours");
        const std::string os = g_app.demo ? "Windows 11 Pro · Sandbox" : Sys().product + " · Build " + std::to_string(Sys().build);
        TextClip(dl, FSemi, 15, ImVec2(hx, y + S(97)), titleW, A(heroInk, .92f), os.c_str());
        TextWrap(dl, FBody, 15, ImVec2(hx, y + S(129)), titleW, A(heroInk, .88f),
                 "Choose which Windows tweaks to apply, remove optional apps, and preview desktop changes.");
        if (Button("##rescan2", ImVec2(hx, y + S(177)), ImVec2(ButtonW("Scan this PC", GRefresh) + S(11), S(35)),
                   scanning ? "Scanning…" : "Scan this PC", P.light ? 1 : 0, !g_app.Busy(), GRefresh))
            g_app.StartScan();

        const float mx = metricStart.x + S(19), mw = metricW - S(38);
        TextClip(dl, FSemi, 16, ImVec2(mx, y + S(38)), mw, heroInk, "Configuration score");
        const float shown = Anim(Id("dashboard-score"), g_app.scanned ? (float)g_app.Score() : 0.0f, 8);
        Text(dl, FDispBold, 56, ImVec2(mx, y + S(64)), heroInk,
             g_app.scanned ? Fmt("%d%%", (int)(shown + .5f)).c_str() : "--");
        if (scanning)
        {
            const float actual = g_app.job.total > 0 ? float(g_app.job.done) / g_app.job.total : 0;
            if (actual > 0) Bar(dl, ImVec2(mx, y + S(142)), ImVec2(mx + mw, y + S(153)), Anim(Id("overview-scan"), actual, 14), heroInk, A(heroInk, .20f));
            else Indeterminate(dl, ImVec2(mx, y + S(142)), ImVec2(mx + mw, y + S(153)), heroInk, A(heroInk, .20f));
            TextClip(dl, FBody, 13, ImVec2(mx, y + S(166)), mw, heroInk, g_app.job.current.c_str());
        }
        else
        {
            const std::string status = g_app.scanned ? "Scanned at " + g_app.scanStamp.substr(11, 5) : "Ready to scan";
            TextClip(dl, FBody, 14, ImVec2(mx, y + S(142)), mw, A(heroInk, .9f), status.c_str());
            TextClip(dl, FBody, 13, ImVec2(mx, y + S(168)), mw, A(heroInk, .84f), "Reversible tweaks in place");
        }

        y += heroH + S(18);
        const float cardW = (width - gap * 2) / 3;
        struct Shortcut { const char* label; const char* hint; View view; ImWchar icon; };
        constexpr Shortcut shortcuts[] = {
            { "Tune Windows", "Browse settings by category", View::Category, GSettings },
            { "Appearance", "Set up Start, wallpaper and pointers", View::Look, GPaint },
            { "Desktop preview", "Compare before and after", View::Preview, GView },
        };
        for (int i = 0; i < 3; ++i)
        {
            const auto& item = shortcuts[i];
            const ImVec2 card(x + (cardW + gap) * i, y), end(card.x + cardW, card.y + S(86));
            ImGui::PushID(i);
            bool hovered = false;
            if (Hit("##shortcut", card, ImVec2(cardW, S(86)), &hovered)) Navigate(item.view);
            const float hover = Anim(ImGui::GetItemID(), hovered ? 1.f : 0.f, 18);
            Surface(dl, card, end, hover);
            const float left = card.x + S(17);
            const ImVec2 badge(left + S(18), card.y + S(27));
            dl->AddCircleFilled(badge, S(17), A(P.accent, .11f + hover * .07f), 28);
            Icon(dl, 15, badge, P.accent, item.icon);
            TextClip(dl, FSemi, 17, ImVec2(left + S(46), card.y + S(14)), cardW - S(80), P.text, item.label);
            TextClip(dl, FBody, 14, ImVec2(left, card.y + S(52)), cardW - S(34), P.dim, item.hint);
            ImGui::PopID();
        }
        y += S(109);

        Text(dl, FDispBold, 24, ImVec2(x, y), P.text, "Presets");
        y += S(43);
        const int cols = width >= S(760) ? 3 : width >= S(440) ? 2 : 1;
        const float cw = (width - gap * (cols - 1)) / cols, ch = S(151);
        for (int i = 0; i < kPresetCount; ++i)
        {
            const auto& preset = kPresets[i];
            const ImVec2 start(x + (i % cols) * (cw + gap), y + (i / cols) * (ch + gap));
            const ImVec2 end(start.x + cw, start.y + ch);
            Surface(dl, start, end);
            const float textX = start.x + S(16), textW = cw - S(32);
            TextClip(dl, FSemi, 17, ImVec2(textX, start.y + S(14)), textW, P.text, preset.name);
            TextWrap(dl, FBody, 13.5f, ImVec2(textX, start.y + S(44)), textW, P.dim, preset.blurb);
            int todo = 0;
            for (const Row& row : g_app.rows)
                todo += InPreset(*row.t, preset) && g_app.CanToggle(row) && !g_app.SwitchOn(row);
            const char* completed = preset.bit == P_LOOK ? "Look tweaks set" : "All set";
            const std::string action = todo ? Fmt("Stage %d", todo) : completed;
            ImGui::PushID(i);
            if (Button("##stage", ImVec2(textX, end.y - S(52)), ImVec2(textW, S(36)), action.c_str(),
                       preset.bit ? 0 : 2, todo > 0 && !g_app.Busy()))
                g_app.StagePreset(preset);
            Mark(std::string("preset:") + preset.id);
            ImGui::PopID();
        }
        y += ((kPresetCount + cols - 1) / cols) * (ch + gap) + S(8);
        EndScroll(y - origin.y);
    }
}
