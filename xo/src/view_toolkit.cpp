// Toolkit: the two-way switches X-Lite ships as ON/OFF scripts (firewall, spooler, updates...).
#include "views.h"
#include "ui.h"
#include "util.h"

using namespace ui;
using namespace xo;

namespace views
{
    void Toolkit(ImVec2 a, ImVec2 b)
    {
        ImVec2 o = BeginScroll("##toolkit", a, ImVec2(b.x - a.x, b.y - a.y));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float padX = S(36);
        const float x0 = o.x + padX, W = b.x - a.x - padX * 2 - S(6);
        float y = o.y + S(30);
        y += PageTitle(dl, ImVec2(x0, y), "TOOLKIT", "Switches",
                       "Things you will want to turn back on now and then: printing, updates, the firewall. Each one is a clean two-way switch, staged like any other change.",
                       std::min(W, S(720))) + S(24);

        std::vector<int> tiles;
        for (size_t i = 0; i < g_app.rows.size(); i++)
            if (g_app.rows[i].t->flags & F_TOOLKIT) tiles.push_back((int)i);
        if (tiles.empty())
        {
            Text(dl, FBody, 13.5f, ImVec2(x0, y), P.mute, "No toolkit switches in this catalog.");
            EndScroll(y + S(60) - o.y);
            return;
        }

        const int cols = W > S(900) ? 3 : 2;
        const float gap = S(12);
        const float cw = (W - gap * (float)(cols - 1)) / (float)cols;
        const float ch = S(134);
        for (size_t k = 0; k < tiles.size(); k++)
        {
            const int idx = tiles[k];
            Row& r = g_app.rows[idx];
            const int col = (int)k % cols, row = (int)k / cols;
            const ImVec2 ta(x0 + (cw + gap) * (float)col, y + (ch + gap) * (float)row), tb(ta.x + cw, ta.y + ch);
            ImGui::PushID(idx);
            // Tiles show the *feature*: "Printing" on/off, not "Turn off printing" applied/not applied.
            std::string feature = r.t->name;
            const bool inverted = StartsWithI(feature, "Turn off ") || StartsWithI(feature, "Disable ");
            if (inverted)
            {
                feature = feature.substr(feature.find(' ', feature.find(' ') + 1) + 1);
                if (!feature.empty() && feature[0] >= 'a' && feature[0] <= 'z') feature[0] = (char)(feature[0] - 'a' + 'A');
            }
            const bool tweakOn = g_app.SwitchOn(r);
            const bool featureOn = inverted ? !tweakOn : tweakOn;
            const float t = Anim(ImGui::GetID("##on"), featureOn ? 1.0f : 0.0f, 18.0f);
            dl->AddRectFilled(ta, tb, P.card, S(6));
            dl->AddRect(ta, tb, r.pending ? A(P.accent, 0.8f) : P.line, S(6), r.pending ? Sf(1.5f) : 1.0f);
            dl->AddRectFilledMultiColor(ImVec2(ta.x + 1, ta.y + 1), ImVec2(tb.x - 1, ta.y + S(54)), A(P.accent, 0.10f * t), A(P.accent, 0.03f * t), 0, 0);
            const float px = ta.x + S(20), pw = cw - S(40);
            const float nameW = pw - SwitchSize().x - S(16);
            const float nh = TextWrap(dl, FDispSemi, 18.0f, ImVec2(px, ta.y + S(17)), nameW, P.text, feature.c_str());
            const bool flipped = Switch("##sw", ImVec2(tb.x - S(20) - SwitchSize().x, ta.y + S(20)), featureOn, g_app.CanToggle(r) && !g_app.Busy(), r.pending != 0);
            Mark("sw:" + r.t->id);
            if (flipped) g_app.Toggle(idx);
            const std::string what = std::string(inverted ? "Off: " : "On: ") + r.t->summary;
            TextWrap(dl, FBody, 12.5f, ImVec2(px, ta.y + S(25) + nh), pw, P.mute, what.c_str());
            // status: feature on / off (or what is staged)
            {
                const char* st = r.pending ? (featureOn ? "WILL TURN ON" : "WILL TURN OFF") : (featureOn ? "On" : "Off");
                if (r.pending) { const float tw = TagW(st); Tag(dl, ImVec2(tb.x - S(20) - tw, tb.y - S(33)), st, P.accent, true); }
                else
                {
                    const float lx = TextR(dl, FSemi, 12.5f, ImVec2(tb.x - S(20), tb.y - S(33)), featureOn ? P.text : P.mute, st);
                    const ImVec2 sq(lx - S(10), tb.y - S(25));
                    if (featureOn) dl->AddRectFilled(ImVec2(sq.x - S(7), sq.y - S(3.5f)), ImVec2(sq.x, sq.y + S(3.5f)), P.accent, S(1.5f));
                    else dl->AddRect(ImVec2(sq.x - S(7), sq.y - S(3.5f)), ImVec2(sq.x, sq.y + S(3.5f)), P.mute, S(1.5f), Sf(1.2f));
                }
            }
            float tx = px;
            if (r.t->tier != Tier::Recommended) tx += Tag(dl, ImVec2(tx, tb.y - S(33)), r.t->tier == Tier::Aggressive ? "AGGRESSIVE" : "RISKY", TierColor(r.t->tier)) + S(6);
            if (r.t->flags & F_REBOOT) Tag(dl, ImVec2(tx, tb.y - S(33)), "RESTART", P.mute);
            ImGui::PopID();
        }
        const int rows = ((int)tiles.size() + cols - 1) / cols;
        y += (ch + gap) * (float)rows + S(40);
        EndScroll(y - o.y);
    }
}
