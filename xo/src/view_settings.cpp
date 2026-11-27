// Settings: appearance, behaviour, data, about.
#include "views.h"
#include "settings.h"
#include "sysinfo.h"
#include "ui.h"
#include "util.h"

using namespace ui;
using namespace xo;

namespace views
{
    static float Section(ImDrawList* dl, float x, float y, const char* title)
    {
        Caps(dl, ImVec2(x, y), P.mute, title, 11.0f);
        return S(28);
    }

    static float SwitchRow(ImDrawList* dl, const char* id, float x, float y, float w, const char* label, const char* sub, bool* v)
    {
        const float h = S(60);
        Text(dl, FSemi, 13.5f, ImVec2(x, y + S(12)), P.text, label);
        Text(dl, FBody, 12.5f, ImVec2(x, y + S(32)), P.mute, sub);
        if (Switch(id, ImVec2(x + w - SwitchSize().x, y + S(20)), *v, true, false)) { *v = !*v; SaveSettings(); }
        Hairline(dl, x, x + w, y + h - 1, P.line);
        return h;
    }

    void SettingsPage(ImVec2 a, ImVec2 b)
    {
        ImVec2 o = BeginScroll("##settings", a, ImVec2(b.x - a.x, b.y - a.y));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float padX = S(36);
        const float x0 = o.x + padX;
        const float W = std::min(b.x - a.x - padX * 2 - S(6), S(860));
        float y = o.y + S(30);
        y += PageTitle(dl, ImVec2(x0, y), "SETTINGS", "Settings", "How XO looks and behaves. Saved to %APPDATA%\\XO\\settings.ini.", W) + S(26);

        // ---- appearance ---------------------------------------------------------------------------
        y += Section(dl, x0, y, "THEME");
        {
            const int n = kThemeCount;
            const float gap = S(12);
            const float cw = (W - gap * (float)(n - 1)) / (float)n, ch = S(118);
            for (int i = 0; i < n; i++)
            {
                const ThemeDef& t = kThemes[i];
                const ImVec2 ca(x0 + (cw + gap) * (float)i, y), cb(ca.x + cw, y + ch);
                ImGui::PushID(i);
                bool hov = false;
                if (Hit("##theme", ca, ImVec2(cw, ch), &hov)) { g_set.theme = i; SaveSettings(); }
                Mark("theme:" + std::to_string(i));
                const bool sel = g_set.theme == i;
                // miniature of the theme itself
                dl->AddRectFilled(ca, cb, t.bg, S(6));
                dl->AddRectFilled(ca, ImVec2(ca.x + cw * 0.28f, cb.y), t.panel, S(6), ImDrawFlags_RoundLeft);
                for (int k = 0; k < 3; k++)
                {
                    const float ry = ca.y + S(16) + (float)k * S(16);
                    dl->AddRectFilled(ImVec2(ca.x + cw * 0.36f, ry), ImVec2(cb.x - S(12), ry + S(10)), t.card, S(2));
                    dl->AddRectFilled(ImVec2(ca.x + cw * 0.36f + S(4), ry + S(3)), ImVec2(ca.x + cw * 0.36f + S(14), ry + S(7)), k == 1 ? t.line2 : t.accent, S(1));
                }
                dl->AddRectFilled(ImVec2(ca.x + S(8), ca.y + S(16)), ImVec2(ca.x + cw * 0.28f - S(8), ca.y + S(20)), t.accent, S(1));
                dl->AddRectFilled(ImVec2(ca.x, cb.y - S(34)), cb, t.card, S(6), ImDrawFlags_RoundBottom);
                Text(dl, FSemi, 12.5f, ImVec2(ca.x + S(12), cb.y - S(26)), t.text, t.name);
                dl->AddRect(ca, cb, sel ? P.accent : (hov ? P.mute : P.line2), S(6), sel ? Sf(2.0f) : 1.0f);
                ImGui::PopID();
                if (hov) { ImGui::SetCursorScreenPos(ca); ImGui::Dummy(ImVec2(cw, ch)); Tooltip(t.blurb); }
            }
            y += ch + S(22);
        }

        Text(dl, FSemi, 13.5f, ImVec2(x0, y), P.text, "Accent");
        Text(dl, FBody, 12.5f, ImVec2(x0, y + S(20)), P.mute, "The colour of switches, progress and anything that is on.");
        {
            float sx = x0 + W - S(14);
            for (int i = kAccentCount - 1; i >= -1; i--)
            {
                ImU32 col = i < 0 ? kThemes[g_set.theme].accent : kAccents[i].col;
                char id[16]; snprintf(id, sizeof(id), "##acc%d", i);
                if (Swatch(id, ImVec2(sx, y + S(18)), S(10), col, g_set.accent == i)) { g_set.accent = i; SaveSettings(); }
                Tooltip(i < 0 ? "Theme default" : kAccents[i].name);
                sx -= S(32);
                if (i == 0) sx -= S(10);
            }
        }
        y += S(50);
        Hairline(dl, x0, x0 + W, y, P.line);
        y += S(4);

        {
            Text(dl, FSemi, 13.5f, ImVec2(x0, y + S(12)), P.text, "Interface size");
            Text(dl, FBody, 12.5f, ImVec2(x0, y + S(32)), P.mute, "On top of your display scaling.");
            static const char* labels[] = { "90%", "100%", "110%", "125%" };
            static const float vals[] = { 0.9f, 1.0f, 1.1f, 1.25f };
            int cur = 1;
            for (int i = 0; i < 4; i++) if (fabsf(g_set.scale - vals[i]) < 0.01f) cur = i;
            if (Segmented("##scale", ImVec2(x0 + W - S(260), y + S(14)), S(260), S(32), &cur, labels, 4)) { g_set.scale = vals[cur]; SaveSettings(); }
            y += S(60);
            Hairline(dl, x0, x0 + W, y - 1, P.line);
        }
        {
            Text(dl, FSemi, 13.5f, ImVec2(x0, y + S(12)), P.text, "Row density");
            Text(dl, FBody, 12.5f, ImVec2(x0, y + S(32)), P.mute, "Compact fits more tweaks on screen.");
            static const char* labels[] = { "Comfortable", "Compact" };
            int cur = g_set.compact ? 1 : 0;
            if (Segmented("##density", ImVec2(x0 + W - S(260), y + S(14)), S(260), S(32), &cur, labels, 2)) { g_set.compact = cur == 1; SaveSettings(); }
            y += S(60);
            Hairline(dl, x0, x0 + W, y - 1, P.line);
        }
        y += SwitchRow(dl, "##motion", x0, y, W, "Motion", "Animate switches, panels and numbers.", &g_set.motion);
        y += S(36);

        // ---- behaviour -----------------------------------------------------------------------------
        y += Section(dl, x0, y, "SAFETY & BEHAVIOUR");
        y += SwitchRow(dl, "##rp", x0, y, W, "Restore point before system changes", "Uses System Restore when it is on for drive C: (XO does not turn it on by itself).", &g_set.restorePoint);
        y += SwitchRow(dl, "##ex", x0, y, W, "Restart Explorer when needed", "Taskbar, Start and Explorer changes show up without signing out.", &g_set.autoExplorer);
        y += SwitchRow(dl, "##paths", x0, y, W, "Show exact changes", "List every registry value, service and task in a tweak's details.", &g_set.showPaths);
        y += S(36);

        // ---- data -------------------------------------------------------------------------------------
        y += Section(dl, x0, y, "FILES");
        {
            const float bw = S(190);
            if (Button("##oj", ImVec2(x0, y), ImVec2(bw, S(34)), "Undo journal", 0, true, GFolder)) OpenFolder(g_app.journalDir);
            if (Button("##ob", ImVec2(x0 + bw + S(10), y), ImVec2(bw, S(34)), "Backups", 0, true, GFolder)) OpenFolder(ProgramDataDir() + L"\\Backups");
            if (Button("##os", ImVec2(x0 + (bw + S(10)) * 2, y), ImVec2(bw, S(34)), "Settings file", 0, true, GFolder)) OpenFolder(AppDataDir());
            y += S(34) + S(40);
        }

        // ---- about ----------------------------------------------------------------------------------
        y += Section(dl, x0, y, "ABOUT");
        Logo(dl, ImVec2(x0, y + S(4)), S(22), P.accent, P.text);
        Text(dl, FDispSemi, 16.0f, ImVec2(x0 + S(66), y + S(4)), P.text, "XO 1.0");
        Text(dl, FMono, 11.0f, ImVec2(x0 + S(66), y + S(26)), P.mute, Fmt("built %s  \xC2\xB7  %zu tweaks", __DATE__, g_app.rows.size()).c_str());
        y += S(48);
        y += TextWrap(dl, FBody, 12.5f, ImVec2(x0, y), W, P.dim,
                      "XO started from a reverse-engineering of the Windows X-Lite Optimum 11 25H2 image: every registry value, service, task and "
                      "app removal it bakes in, plus documented Microsoft policies for the newer AI and telemetry features. It runs entirely on this PC, "
                      "needs no installer, and never sends anything anywhere. Tweaks marked X-LITE came from that image; the rest name their source in the details.") + S(40);
        EndScroll(y - o.y);
    }
}
