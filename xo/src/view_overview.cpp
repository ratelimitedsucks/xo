// Overview: score instrument, this-PC card, presets, category breakdown.
#include "views.h"
#include "settings.h"
#include "sysinfo.h"
#include "ui.h"
#include "util.h"

using namespace ui;
using namespace xo;

namespace views
{
    static void Card(ImDrawList* dl, ImVec2 a, ImVec2 b, bool hover = false)
    {
        dl->AddRectFilled(a, b, hover ? P.cardHi : P.card, S(6));
        dl->AddRect(a, b, hover ? P.line2 : P.line, S(6), 1.0f);
    }

    void Overview(ImVec2 a, ImVec2 b)
    {
        ImVec2 o = BeginScroll("##overview", a, ImVec2(b.x - a.x, b.y - a.y));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float padX = S(36);
        const float x0 = o.x + padX;
        const float W = b.x - a.x - padX * 2 - S(6);
        float y = o.y + S(30);

        // ---- hero: score instrument + this PC ---------------------------------------------
        const float heroH = S(268);
        const float gap = S(16);
        const float sideW = std::max(S(300), W * 0.34f);
        const float scoreW = W - sideW - gap;
        {
            const ImVec2 ha(x0, y), hb(x0 + scoreW, y + heroH);
            Card(dl, ha, hb);
            dl->PushClipRect(ha, hb, true);
            Grid(dl, ImVec2(ha.x + scoreW * 0.52f, ha.y), hb, S(14), A(P.text, P.light ? 0.10f : 0.055f));
            dl->PopClipRect();
            const float px = ha.x + S(28);
            Caps(dl, ImVec2(px, ha.y + S(24)), P.accent, "OPTIMIZATION", 11.0f);

            const int score = g_app.Score();
            const float shown = Anim(Id("##score"), g_app.scanned ? (float)score : 0.0f, 6.0f);
            char num[16]; snprintf(num, sizeof(num), "%d", (int)(shown + 0.5f));
            const ImVec2 ns = Measure(FDispBold, 96.0f, num);
            Text(dl, FDispBold, 96.0f, ImVec2(px - S(4), ha.y + S(36)), g_app.scanned ? P.text : P.faint, num);
            Text(dl, FDispSemi, 30.0f, ImVec2(px + ns.x + S(2), ha.y + S(56)), P.mute, "%");
            const char* verdict = !g_app.scanned ? "Reading this PC\xE2\x80\xA6" : score >= 85 ? "Tuned. Little left to do." :
                                  score >= 55 ? "Good, with room to tighten." : score >= 25 ? "Mostly stock Windows." : "Stock Windows. Lots to gain.";
            Text(dl, FSemi, 14.0f, ImVec2(px + ns.x + S(36), ha.y + S(68)), P.text, verdict);
            Text(dl, FBody, 12.5f, ImVec2(px + ns.x + S(36), ha.y + S(90)), P.mute, "Share of reversible tweaks already in place");

            // tick meter across the bottom: applied + partial
            int partial = 0;
            for (const Row& r : g_app.rows) partial += r.state == State::Partial && r.t->tier != Tier::Destructive;
            const float frac = shown / 100.0f;
            TickMeter(dl, ImVec2(px, hb.y - S(74)), ImVec2(hb.x - S(28), hb.y - S(50)), frac, 60, P.accent, P.line2);

            // stat strip
            int applied = g_app.CountState(State::Applied) + g_app.CountState(State::NotPresent);
            int avail = g_app.CountState(State::NotApplied) + g_app.CountState(State::Partial);
            int na = g_app.CountState(State::NotApplicable);
            struct Stat { const char* k; int v; ImU32 c; } stats[] = {
                { "APPLIED", applied, P.text }, { "AVAILABLE", avail, P.text }, { "PENDING", g_app.PendingCount(), g_app.PendingCount() ? P.accent : P.text },
                { "NOT FOR THIS PC", na, P.mute },
            };
            float sx = px;
            for (const Stat& s : stats)
            {
                char v[16]; snprintf(v, sizeof(v), "%d", s.v);
                const float vw = Measure(FDispSemi, 18.0f, v).x;
                Text(dl, FDispSemi, 18.0f, ImVec2(sx, hb.y - S(38)), g_app.scanned ? s.c : P.faint, v);
                const float kw = Caps(dl, ImVec2(sx + vw + S(8), hb.y - S(33)), P.faint, s.k, 10.0f);
                sx += vw + S(8) + kw + S(26);
            }
        }
        {
            const ImVec2 sa(x0 + scoreW + gap, y), sb(x0 + W, y + heroH);
            Card(dl, sa, sb);
            const float px = sa.x + S(24), pw = sb.x - sa.x - S(48);
            float yy = sa.y + S(24);
            Caps(dl, ImVec2(px, yy), P.faint, "THIS PC", 11.0f);
            yy += S(24);
            std::string os = g_app.demo ? "Windows 11 Pro 25H2" : Sys().product + (Sys().displayVersion.empty() ? "" : " " + Sys().displayVersion);
            TextClip(dl, FDispSemi, 19.0f, ImVec2(px, yy), pw, P.text, os.c_str());
            yy += S(28);
            std::string build = g_app.demo ? "Build 26200.7019  \xC2\xB7  sandboxed demo" : Fmt("Build %u.%u  \xC2\xB7  %s", Sys().build, Sys().ubr, Sys().computer.c_str());
            TextClip(dl, FMono, 11.5f, ImVec2(px, yy), pw, P.mute, build.c_str());
            yy += S(30);

            auto kv = [&](const char* k, const char* v, ImU32 vc) {
                Text(dl, FBody, 12.5f, ImVec2(px, yy), P.mute, k);
                TextR(dl, FSemi, 12.5f, ImVec2(px + pw, yy), vc, v);
                yy += S(24);
                Hairline(dl, px, px + pw, yy - S(5), P.line);
            };
            const bool elevated = g_app.demo || Sys().elevated;
            kv("Rights", elevated ? (g_app.demo ? "Sandbox" : (Sys().otherAccount ? "Other admin account" : "Administrator")) : "Read-only",
               elevated && !Sys().otherAccount ? P.accent : P.warn);
            kv("Tweaks in catalog", std::to_string(g_app.rows.size()).c_str(), P.text);
            kv("Undo sessions", std::to_string(g_app.sessions.size()).c_str(), P.text);
            kv("Restore point first", g_set.restorePoint ? "On" : "Off", g_set.restorePoint ? P.text : P.warn);
            yy += S(4);
            const float bw = (pw - S(8)) * 0.5f;
            if (Button("##rescan2", ImVec2(px, sb.y - S(50)), ImVec2(bw, S(32)), g_app.job.kind == JobKind::Scan ? "Scanning" : "Rescan", 0, !g_app.Busy(), GRefresh))
                g_app.StartScan();
            if (Button("##activity", ImVec2(px + bw + S(8), sb.y - S(50)), ImVec2(bw, S(32)), "Undo history", 0, true, GHistory))
                Navigate(View::Activity);
        }
        y += heroH + S(40);

        // ---- presets -------------------------------------------------------------------------
        Caps(dl, ImVec2(x0, y), P.mute, "PRESETS", 11.0f);
        TextR(dl, FBody, 12.5f, ImVec2(x0 + W, y - S(2)), P.faint, "Staging a preset only marks changes. Nothing happens until you apply.");
        y += S(26);
        {
            const int n = kPresetCount;
            const float cw = (W - S(12) * (float)(n - 1)) / (float)n;
            const float ch = S(176);
            for (int i = 0; i < n; i++)
            {
                const PresetInfo& p = kPresets[i];
                const ImVec2 ca(x0 + (cw + S(12)) * (float)i, y), cb(ca.x + cw, y + ch);
                int total = 0, todo = 0, staged = 0, destructive = 0;
                for (const Row& r : g_app.rows)
                {
                    if (!InPreset(*r.t, p)) continue;
                    total++;
                    if (r.t->tier == Tier::Destructive) destructive++;
                    if (r.pending > 0) staged++;
                    else if (g_app.CanToggle(r) && !(r.state == State::Applied || r.state == State::NotPresent)) todo++;
                }
                ImGui::PushID(i);
                bool hov = false;
                ImGui::SetNextItemAllowOverlap();
                Hit("##card", ca, ImVec2(cw, ch), &hov);
                const float hv = Anim(ImGui::GetItemID(), hov ? 1.0f : 0.0f, 20.0f);
                Card(dl, ca, cb, hv > 0.5f);
                const float px = ca.x + S(18), pw = cw - S(36);
                char idx[8]; snprintf(idx, sizeof(idx), "P%d", i + 1);
                Text(dl, FMono, 11.0f, ImVec2(px, ca.y + S(18)), p.bit == 0 ? P.danger : P.faint, idx);
                if (p.bit == 0) TextR(dl, FBody, 11.5f, ImVec2(cb.x - S(18), ca.y + S(17)), P.danger, Fmt("%d risky", destructive).c_str());
                Text(dl, FDispSemi, 19.0f, ImVec2(px, ca.y + S(38)), P.text, p.name);
                TextWrap(dl, FBody, 12.5f, ImVec2(px, ca.y + S(66)), pw, P.mute, p.blurb);
                const std::string cnt = Fmt("%d tweaks  \xC2\xB7  %d to do", total, todo);
                Text(dl, FMono, 11.0f, ImVec2(px, cb.y - S(66)), P.dim, cnt.c_str());
                const char* label = staged && !todo ? "Staged" : todo ? "Stage" : "All set";
                char lab[40]; snprintf(lab, sizeof(lab), todo ? "%s %d" : "%s", label, todo);
                if (Button("##stage", ImVec2(px, cb.y - S(46)), ImVec2(pw, S(32)), lab, todo ? (p.bit ? 1 : 2) : 0, todo > 0 && !g_app.Busy()))
                {
                    g_app.StagePreset(p);
                    if (p.bit == 0) g_ui.tierFilter = 0;
                }
                Mark(std::string("preset:") + p.id);
                if (p.bit == 0) Tooltip("Stages everything the X-Lite image does, including Defender off, Windows Update off, service deletion and whole-drive compression. You will be asked to confirm.");
                ImGui::PopID();
            }
            y += ch + S(40);
        }

        // ---- categories ------------------------------------------------------------------------
        Caps(dl, ImVec2(x0, y), P.mute, "BY CATEGORY", 11.0f);
        y += S(26);
        {
            const int cols = W > S(980) ? 4 : 3;
            const float cw = (W - S(12) * (float)(cols - 1)) / (float)cols;
            const float ch = S(86);
            for (int c = 0; c < (int)Category::Count; c++)
            {
                const int col = c % cols, row = c / cols;
                const ImVec2 ca(x0 + (cw + S(12)) * (float)col, y + (ch + S(12)) * (float)row), cb(ca.x + cw, ca.y + ch);
                ImGui::PushID(c + 100);
                bool hov = false;
                if (Hit("##cat", ca, ImVec2(cw, ch), &hov)) Navigate(View::Category, (Category)c);
                const float hv = Anim(ImGui::GetItemID(), hov ? 1.0f : 0.0f, 20.0f);
                Card(dl, ca, cb, hv > 0.5f);
                int applied = 0;
                const int total = g_app.CountIn((Category)c, &applied);
                char num[8]; snprintf(num, sizeof(num), "%02d", c + 1);
                Text(dl, FMono, 11.0f, ImVec2(ca.x + S(16), ca.y + S(16)), Mix(P.faint, P.accent, hv), num);
                Text(dl, FSemi, 14.0f, ImVec2(ca.x + S(42), ca.y + S(13)), P.text, CatInfo((Category)c).label);
                char frac[32]; snprintf(frac, sizeof(frac), "%d/%d", applied, total);
                TextR(dl, FMono, 11.0f, ImVec2(cb.x - S(16), ca.y + S(16)), P.mute, frac);
                const float f = total ? (float)applied / (float)total : 0.0f;
                TickMeter(dl, ImVec2(ca.x + S(16), cb.y - S(30)), ImVec2(cb.x - S(16), cb.y - S(18)), g_app.scanned ? f : 0.0f, 24, P.accent, P.line2);
                ImGui::PopID();
            }
            const int rowsN = ((int)Category::Count + cols - 1) / cols;
            y += (ch + S(12)) * (float)rowsN + S(30);
        }

        // ---- footer ---------------------------------------------------------------------------------
        Hairline(dl, x0, x0 + W, y, P.line);
        y += S(16);
        int xl = 0, ms = 0, cm = 0;
        for (const Row& r : g_app.rows)
        {
            if (r.t->src == Source::Microsoft) ms++;
            else if (r.t->src == Source::Community) cm++;
            else xl++;
        }
        const std::string foot = Fmt("%d tweaks from the X-Lite Optimum 11 25H2 image  \xC2\xB7  %d documented Microsoft settings  \xC2\xB7  %d community  \xC2\xB7  Everything runs locally; XO sends nothing anywhere.", xl, ms, cm);
        TextWrap(dl, FBody, 12.0f, ImVec2(x0, y), W, P.faint, foot.c_str());
        y += S(50);
        EndScroll(y - o.y);
    }
}
