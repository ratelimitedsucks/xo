// Category pages, search results and the tweak rows they share.
#include "views.h"
#include "settings.h"
#include "sysinfo.h"
#include "ui.h"
#include "util.h"
#include "gfx.h"
#include <algorithm>
#include <unordered_map>

using namespace ui;
using namespace xo;

namespace views
{
    // ---- state badge ----------------------------------------------------------------------------
    void StateBadge(ImDrawList* dl, ImVec2 rc, const Row& r, bool showLabel)
    {
        const char* label = StateLabel(r.state);
        ImU32 col = StateColor(r.state);
        if (!g_app.scanned) { label = "Scanning"; col = P.faint; }
        if (r.state == State::NotPresent) label = "Nothing to remove";
        if (r.lastFailed) { label = "Failed"; col = P.danger; }

        float x = rc.x;
        if (r.pending)
        {
            const char* p = r.pending > 0 ? "WILL APPLY" : "WILL REVERT";
            const float tw = TagW(p);
            Tag(dl, ImVec2(x - tw, rc.y - S(9)), p, P.accent, true);
            return;
        }
        if (showLabel)
        {
            const ImVec2 ts = Measure(FBody, 12.5f, label);
            x -= ts.x;
            Text(dl, FBody, 12.5f, ImVec2(x, rc.y - ts.y * 0.5f - S(1)), r.state == State::Applied || r.state == State::NotPresent ? P.text : P.mute, label);
            x -= S(10);
        }
        // indicator: filled square = applied, half = partial, hollow = not applied
        const float s = S(7);
        const ImVec2 a(x - s, rc.y - s * 0.5f), b(x, rc.y + s * 0.5f);
        switch (r.state)
        {
        case State::Applied:
        case State::NotPresent: dl->AddRectFilled(a, b, col, S(1.5f)); break;
        case State::Partial:
            dl->AddRect(a, b, col, S(1.5f), Sf(1.2f));
            dl->AddRectFilled(a, ImVec2((a.x + b.x) * 0.5f, b.y), col, S(1.5f));
            break;
        default: dl->AddRect(a, b, col, S(1.5f), Sf(1.2f)); break;
        }
    }

    // ---- previews for the expanded rows (real screenshots captured on a 25H2 machine) ----------
    static Texture* PreviewFor(const std::string& id)
    {
        static std::unordered_map<std::string, Texture> cache;
        auto it = cache.find(id);
        if (it != cache.end()) return it->second ? &it->second : nullptr;
        Texture t;
        std::wstring p = ExeDir() + L"\\previews\\" + W(id) + L".png";
        if (FileExists(p)) t = gfx::LoadImage(p.c_str());
        cache[id] = t;
        return cache[id] ? &cache[id] : nullptr;
    }

    // ---- right-click menu on a row ---------------------------------------------------------------
    static void RowMenu(int idx, bool expanded)
    {
        Row& r = g_app.rows[idx];
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(6), S(6)));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, S(1)));
        ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.0f, 0.5f));
        ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, S(6));
        ImGui::PushStyleColor(ImGuiCol_PopupBg, P.raised);
        ImGui::PushStyleColor(ImGuiCol_Border, P.line2);
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, A(P.text, 0.07f));
        ImGui::PushStyleColor(ImGuiCol_HeaderActive, A(P.text, 0.12f));
        ImGui::PushStyleColor(ImGuiCol_Text, P.text);
        ImGui::PushStyleColor(ImGuiCol_TextDisabled, P.faint);
        ImGui::PushStyleColor(ImGuiCol_Separator, P.line);
        if (ImGui::BeginPopup("##rowctx"))
        {
            ImGui::PushFont(Font(FBody), 13.0f * scale);
            const ImVec2 sz(S(230), S(28));
            auto item = [&](const char* label, bool enabled) {
                const bool hit = ImGui::Selectable(label, false, enabled ? 0 : ImGuiSelectableFlags_Disabled, sz);
                Mark(std::string("menu:") + Trim(label));
                return hit;
            };
            const bool sat = r.state == State::Applied || r.state == State::NotPresent;
            const bool can = g_app.CanToggle(r) && !g_app.Busy();
            if (item("   Stage: apply", can && !sat && r.pending <= 0)) g_app.SetPending(idx, 1);
            if (item("   Stage: revert to Windows default", can && sat && !r.oneWay && r.pending >= 0)) g_app.SetPending(idx, -1);
            if (item("   Clear staged change", r.pending != 0)) g_app.SetPending(idx, 0);
            ImGui::Separator();
            if (item(expanded ? "   Hide details" : "   Show details", true)) g_ui.expanded = expanded ? -1 : idx;
            if (item("   Copy what it changes", true))
            {
                std::string txt = r.t->name + "\r\n";
                for (const Action& act : r.t->apply) txt += "  " + Engine::Describe(act) + "\r\n";
                ImGui::SetClipboardText(txt.c_str());
            }
            if (item("   Copy tweak id", true)) ImGui::SetClipboardText(r.t->id.c_str());
            ImGui::PopFont();
            ImGui::EndPopup();
        }
        ImGui::PopStyleColor(7);
        ImGui::PopStyleVar(4);
    }

    // ---- one row ------------------------------------------------------------------------------
    struct RowLayout { float collapsed, details, warning, changes, undo, meta, preview; };

    static const char* UndoText(const Row& r)
    {
        if (r.oneWay) return "One-way. XO keeps an undo journal of what it can (Activity), and a restore point is made before system changes. Deleted packages come back from the Microsoft Store.";
        if (r.t->flags & F_REVERT_DELETES) return "Switching it off removes the values XO set, so Windows falls back to its default.";
        return "Switching it off restores the Windows default. Undo in Activity puts back exactly what this PC had before.";
    }

    static float RowHeight(const Row& r, float w, bool expanded, RowLayout* lay)
    {
        const float collapsed = S(g_set.compact ? 54 : 64);
        if (!expanded) { if (lay) lay->collapsed = collapsed; return collapsed; }
        const float tw = w - S(72) - S(24);
        RowLayout L{};
        L.collapsed = collapsed;
        L.details = WrapHeight(FBody, 13.0f, tw, r.t->details.c_str()) + S(14);
        L.warning = r.t->warning.empty() ? 0 : WrapHeight(FBody, 12.5f, tw - S(34), r.t->warning.c_str()) + S(22) + S(12);
        if (g_set.showPaths)
        {
            size_t n = r.t->apply.size() + (r.t->detect.empty() ? 0 : r.t->detect.size());
            L.changes = S(24) + (float)n * S(20) + S(10);
        }
        L.undo = S(22) + WrapHeight(FBody, 12.5f, tw, UndoText(r)) + S(12);
        L.meta = S(30);
        Texture* pv = PreviewFor(r.t->id);
        L.preview = pv ? S(24) + std::min(S(260), (float)pv->h * (tw / (float)pv->w)) + S(12) : 0;
        if (lay) *lay = L;
        return L.collapsed + L.details + L.warning + L.changes + L.undo + L.meta + L.preview + S(10);
    }

    static void DrawRow(ImDrawList* dl, int idx, ImVec2 a, float w, float h, bool expanded, const RowLayout& L, bool last, int corners)
    {
        Row& r = g_app.rows[idx];
        const Tweak& t = *r.t;
        ImGui::PushID(idx);
        const ImVec2 b(a.x + w, a.y + h);

        bool hov = false;
        ImGui::SetNextItemAllowOverlap();
        const bool clicked = Hit("##row", a, ImVec2(w, L.collapsed), &hov);
        const bool rightClicked = ImGui::IsItemClicked(ImGuiMouseButton_Right);
        Mark("row:" + t.id);
        const float hv = Anim(ImGui::GetItemID(), hov ? 1.0f : 0.0f, 24.0f);
        const float ex = Anim(ImGui::GetItemID() + 3, expanded ? 1.0f : 0.0f, 22.0f);
        const float R = S(6);
        const ImDrawFlags rc = corners ? corners : ImDrawFlags_RoundNone;
        if (hv > 0.01f || ex > 0.01f) dl->AddRectFilled(a, b, A(P.text, 0.025f * hv + 0.02f * ex), corners ? R : 0, rc);
        if (r.pending) dl->AddRectFilled(ImVec2(a.x, a.y), ImVec2(a.x + S(3), b.y), P.accent, corners ? R : 0,
                                         ((corners & ImDrawFlags_RoundTop) ? ImDrawFlags_RoundTopLeft : 0) |
                                         ((corners & ImDrawFlags_RoundBottom) ? ImDrawFlags_RoundBottomLeft : 0) |
                                         (corners ? 0 : ImDrawFlags_RoundNone));
        if (!last) Hairline(dl, a.x + S(16), b.x - S(16), b.y - 1, P.line);

        // switch
        const ImVec2 ss = SwitchSize();
        const float cy = a.y + L.collapsed * 0.5f;
        const bool can = g_app.CanToggle(r) && !g_app.Busy();
        const bool flipped = Switch("##sw", ImVec2(a.x + S(18), floorf(cy - ss.y * 0.5f)), g_app.SwitchOn(r), can, r.pending != 0);
        Mark("sw:" + t.id);
        if (flipped) g_app.Toggle(idx);
        if (!g_app.CanToggle(r) && g_app.scanned)
        {
            if (r.state == State::NotApplicable) Tooltip(t.minBuild ? Fmt("Needs Windows build %u or newer.", t.minBuild).c_str() : "Not available on this Windows version.");
            else if (r.state == State::NotPresent) Tooltip("Everything this removes is already gone from this PC.");
            else if (r.oneWay) Tooltip("Already applied, and this change cannot be switched back. Use Activity > Undo or a restore point.");
        }

        // texts
        const float tx = a.x + S(72);
        const float right = b.x - S(46);
        const float stateW = S(150);
        const float nameMax = right - stateW - tx - S(12);
        const ImVec2 ns = Measure(FSemi, 14.0f, t.name.c_str());
        const float ny = g_set.compact ? cy - S(17) : cy - S(19);
        TextClip(dl, FSemi, 14.0f, ImVec2(tx, ny), nameMax, P.text, t.name.c_str());
        float tagX = tx + std::min(ns.x, nameMax) + S(10);
        const float tagY = ny + (ns.y - S(18)) * 0.5f + S(1);
        auto tag = [&](const char* label, ImU32 col) {
            if (tagX + TagW(label) > right - stateW) return;
            tagX += Tag(dl, ImVec2(tagX, tagY), label, col) + S(6);
        };
        if (t.tier != Tier::Recommended) tag(t.tier == Tier::Aggressive ? "AGGRESSIVE" : "RISKY", TierColor(t.tier));
        if (t.src == Source::XLiteImage || t.src == Source::XLiteSetup || t.src == Source::XLiteToolkit) tag("X-LITE", P.faint);
        if (r.oneWay) tag("ONE-WAY", P.faint);
        TextClip(dl, FBody, 12.5f, ImVec2(tx, ny + S(g_set.compact ? 19 : 21)), right - stateW - tx, P.mute, t.summary.c_str());

        StateBadge(dl, ImVec2(right, cy), r);
        // chevron
        const float rot = ex;
        const ImVec2 cc(b.x - S(24), cy);
        Icon(dl, 10.0f, cc, Mix(P.faint, P.dim, hv), rot > 0.5f ? GChevronUp : GChevronDown);

        if (clicked) g_ui.expanded = expanded ? -1 : idx;
        if (rightClicked) ImGui::OpenPopup("##rowctx");
        RowMenu(idx, expanded);

        if (expanded)
        {
            const float tw = w - S(72) - S(24);
            float y = a.y + L.collapsed - S(4);
            y += TextWrap(dl, FBody, 13.0f, ImVec2(tx, y), tw, P.dim, t.details.c_str()) + S(14);
            if (!t.warning.empty())
            {
                const float wh = L.warning - S(12);
                dl->AddRectFilled(ImVec2(tx, y), ImVec2(tx + tw, y + wh), A(P.warn, 0.07f), S(4));
                dl->AddRectFilled(ImVec2(tx, y), ImVec2(tx + S(2), y + wh), P.warn);
                Icon(dl, 13.0f, ImVec2(tx + S(18), y + S(19)), P.warn, GWarning);
                TextWrap(dl, FBody, 12.5f, ImVec2(tx + S(34), y + S(11)), tw - S(34) - S(12), Mix(P.warn, P.text, 0.35f), t.warning.c_str());
                y += L.warning;
            }
            if (g_set.showPaths)
            {
                Caps(dl, ImVec2(tx, y), P.faint, "WHAT IT CHANGES", 10.0f);
                y += S(24);
                auto line = [&](const Action& act, const Probe* pr) {
                    const std::string d = Engine::Describe(act);
                    const ImU32 mark = !pr ? P.faint : pr->r == ProbeResult::Match ? P.accent : pr->r == ProbeResult::Differs ? P.mute : P.faint;
                    if (pr && pr->r == ProbeResult::Match) CheckMark(dl, ImVec2(tx + S(5), y + S(8)), S(9), mark, 1.5f);
                    else if (pr && pr->r == ProbeResult::Absent) Hairline(dl, tx + S(1), tx + S(9), y + S(8), mark);
                    else dl->AddRect(ImVec2(tx + S(2), y + S(5)), ImVec2(tx + S(8), y + S(11)), mark, S(1), 1.0f);
                    std::string now = pr ? "now: " + pr->current : std::string();
                    const float nw = now.empty() ? 0 : Measure(FMono, 11.5f, now.c_str()).x;
                    TextClip(dl, FMono, 11.5f, ImVec2(tx + S(18), y + S(1)), tw - S(18) - nw - S(16), P.dim, d.c_str());
                    if (!now.empty()) TextR(dl, FMono, 11.5f, ImVec2(tx + tw, y + S(1)), P.faint, now.c_str());
                    y += S(20);
                };
                const bool probesFromApply = t.detect.empty();
                for (size_t i = 0; i < t.apply.size(); i++)
                    line(t.apply[i], probesFromApply && i < r.probes.size() ? &r.probes[i] : nullptr);
                for (size_t i = 0; i < t.detect.size(); i++)
                    line(t.detect[i], i < r.probes.size() ? &r.probes[i] : nullptr);
                y += S(10);
            }
            Caps(dl, ImVec2(tx, y), P.faint, r.oneWay ? "UNDO \xC2\xB7 ONE-WAY" : "UNDO", 10.0f);
            y += S(22);
            y += TextWrap(dl, FBody, 12.5f, ImVec2(tx, y), tw, P.mute, UndoText(r)) + S(12);

            // meta line
            float mx = tx;
            auto meta = [&](const char* s, ImU32 col) {
                const ImVec2 ms = Measure(FBody, 12.0f, s);
                Text(dl, FBody, 12.0f, ImVec2(mx, y + S(2)), col, s);
                mx += ms.x + S(18);
            };
            meta(SourceLabel(t.src), P.dim);
            meta(r.needsAdmin ? "Needs administrator" : "No administrator needed", r.needsAdmin ? P.mute : P.dim);
            if (t.flags & F_REBOOT) meta("Restart required", P.warn);
            else if (t.flags & F_SIGNOUT) meta("Sign out required", P.warn);
            else if (t.flags & F_EXPLORER) meta("Explorer restart", P.mute);
            if (t.flags & F_SLOW) meta("Takes a long time", P.warn);
            if (t.minBuild) meta(Fmt("Build %u+", t.minBuild).c_str(), P.mute);
            meta(t.id.c_str(), P.faint);
            if (r.lastFailed) meta(("Last error: " + r.lastError).c_str(), P.danger);
            y += L.meta;
            if (Texture* pv = PreviewFor(t.id))
            {
                Caps(dl, ImVec2(tx, y), P.faint, "ON A 25H2 PC", 10.0f);
                y += S(24);
                const float ph = L.preview - S(36);
                const float pw = (float)pv->w * (ph / (float)pv->h);
                dl->AddImageRounded(pv->Ref(), ImVec2(tx, y), ImVec2(tx + pw, y + ph), ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, S(4));
                dl->AddRect(ImVec2(tx, y), ImVec2(tx + pw, y + ph), P.line2, S(4));
            }
        }
        ImGui::PopID();
    }

    // ---- list -----------------------------------------------------------------------------------
    void TweakList(const char* id, const std::vector<int>& rows, ImVec2 a, ImVec2 b, float topPad, bool groupHeaders,
                   const std::function<float(ImVec2, float)>& header)
    {
        const float padX = S(36);
        ImVec2 o = BeginScroll(id, a, ImVec2(b.x - a.x, b.y - a.y));
        if (g_ui.scrollTo >= 0) { ImGui::SetScrollY(g_ui.scrollTo); g_ui.scrollTo = -1; }
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float w = b.x - a.x - padX * 2 - S(6);
        float y = o.y + topPad;
        if (header) y += header(ImVec2(o.x + padX, y), w);

        if (rows.empty())
        {
            Text(dl, FBody, 13.5f, ImVec2(o.x + padX, y + S(20)), P.mute, g_app.scanned ? "Nothing here with the current filters." : "Scanning…");
            y += S(80);
        }

        // Pass 1: layout (rows grouped into bordered panels, one per category when grouping)
        struct Item { int idx; float y, h; RowLayout L; bool first, last; };
        struct Group { float y0, y1; int cat; };
        std::vector<Item> items;
        std::vector<Group> groups;
        items.reserve(rows.size());
        int prevCat = -2;
        for (size_t i = 0; i < rows.size(); i++)
        {
            const int idx = rows[i];
            const Row& r = g_app.rows[idx];
            const int cat = groupHeaders ? (int)r.t->cat : -1;
            if (cat != prevCat)
            {
                if (!groups.empty()) { groups.back().y1 = y; y += S(26); }
                if (groupHeaders) y += S(24);
                groups.push_back({ y, y, cat });
                prevCat = cat;
            }
            Item it{};
            it.idx = idx; it.y = y;
            it.h = RowHeight(r, w, g_ui.expanded == idx, &it.L);
            it.first = groups.back().y0 == y;
            if (g_ui.scrollToRow == idx)
            {
                ImGui::SetScrollY(std::max(0.0f, it.y - o.y - S(140)));
                g_ui.scrollToRow = -1;
            }
            items.push_back(it);
            y += it.h;
        }
        if (!groups.empty()) groups.back().y1 = y;
        for (size_t i = 0; i < items.size(); i++)
            items[i].last = i + 1 == items.size() || (groupHeaders && g_app.rows[items[i + 1].idx].t->cat != g_app.rows[items[i].idx].t->cat);

        // Pass 2: draw
        const float R = S(6);
        for (const Group& g : groups)
        {
            if (g.cat >= 0)
            {
                char k[64]; snprintf(k, sizeof(k), "%02d  %s", g.cat + 1, CatInfo((Category)g.cat).label);
                Caps(dl, ImVec2(o.x + padX, g.y0 - S(24)), P.mute, k, 11.0f);
            }
            if (InView(g.y0, g.y1)) dl->AddRectFilled(ImVec2(o.x + padX, g.y0), ImVec2(o.x + padX + w, g.y1), P.card, R);
        }
        for (const Item& it : items)
        {
            if (!InView(it.y - S(10), it.y + it.h + S(10))) continue;
            DrawRow(dl, it.idx, ImVec2(o.x + padX, it.y), w, it.h, g_ui.expanded == it.idx, it.L, it.last,
                    (it.first ? ImDrawFlags_RoundTop : 0) | (it.last ? ImDrawFlags_RoundBottom : 0));
        }
        for (const Group& g : groups)
            if (InView(g.y0, g.y1)) dl->AddRect(ImVec2(o.x + padX, g.y0), ImVec2(o.x + padX + w, g.y1), P.line, R, 1.0f);
        y += S(40);
        EndScroll(y - o.y);
    }

    // ---- category page --------------------------------------------------------------------------
    static bool PassFilter(const Row& r)
    {
        if (g_ui.tierFilter == 1 && r.t->tier != Tier::Recommended) return false;
        if (g_ui.tierFilter == 2 && r.t->tier != Tier::Aggressive) return false;
        if (g_ui.tierFilter == 3 && r.t->tier != Tier::Destructive) return false;
        if (g_ui.hideApplied && r.pending == 0 && (r.state == State::Applied || r.state == State::NotPresent)) return false;
        return true;
    }

    static float FilterBar(ImDrawList* dl, ImVec2 p, float w, const std::vector<int>& all, std::vector<int>& visible)
    {
        int counts[4] = { 0, 0, 0, 0 };
        for (int i : all)
        {
            counts[0]++;
            counts[1 + (int)g_app.rows[i].t->tier]++;
        }
        const char* labels[4] = { "All", "Recommended", "Aggressive", "Risky" };
        float x = p.x;
        for (int k = 0; k < 4; k++)
        {
            if (k > 0 && counts[k] == 0) continue;
            char id[16]; snprintf(id, sizeof(id), "##tf%d", k);
            if (Pill(id, ImVec2(x, p.y), labels[k], g_ui.tierFilter == k, counts[k])) g_ui.tierFilter = k;
            char buf[64]; snprintf(buf, sizeof(buf), "%s  %d", labels[k], counts[k]);
            x += PillW(buf) + S(6);
        }
        // right side: hide applied + stage all
        float rx = p.x + w;
        int stageable = 0;
        for (int i : visible)
        {
            const Row& r = g_app.rows[i];
            if (r.t->tier != Tier::Destructive && g_app.CanToggle(r) && r.pending == 0 && !(r.state == State::Applied || r.state == State::NotPresent)) stageable++;
        }
        char sb[48]; snprintf(sb, sizeof(sb), "Turn on all %d", stageable);
        const float bw = ButtonW(sb);
        rx -= bw;
        if (Button("##stageall", ImVec2(rx, p.y - S(1)), ImVec2(bw, S(30)), sb, 0, stageable > 0 && !g_app.Busy()))
            for (int i : visible)
            {
                Row& r = g_app.rows[i];
                if (r.t->tier != Tier::Destructive && g_app.CanToggle(r) && r.pending == 0 && !(r.state == State::Applied || r.state == State::NotPresent)) r.pending = 1;
            }
        Tooltip("Stages every reversible, non-risky tweak shown here. Nothing changes until you apply.");
        const ImVec2 cs = Measure(FBody, 13.0f, "Hide applied");
        rx -= S(20) + S(24) + cs.x;
        Checkbox("##hideapplied", ImVec2(rx, p.y + S(6)), &g_ui.hideApplied, "Hide applied");
        (void)dl;
        return S(30);
    }

    void CategoryPage(ImVec2 a, ImVec2 b)
    {
        const Category c = g_ui.cat;
        std::vector<int> all, visible;
        for (size_t i = 0; i < g_app.rows.size(); i++)
            if (g_app.rows[i].t->cat == c && !(g_app.rows[i].t->flags & F_APP_PICK))
            {
                all.push_back((int)i);
                if (PassFilter(g_app.rows[i])) visible.push_back((int)i);
            }
        if (g_ui.tierFilter && visible.empty() && !all.empty() && !g_ui.hideApplied) g_ui.tierFilter = 0;

        auto header = [&](ImVec2 p, float w) -> float {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            char kicker[48]; snprintf(kicker, sizeof(kicker), "CATEGORY %02d", (int)c + 1);
            float y = p.y;
            const float titleW = w - S(260);
            y += PageTitle(dl, p, kicker, CatInfo(c).label, CatInfo(c).blurb, titleW);
            // right: applied meter
            int applied = 0;
            const int total = g_app.CountIn(c, &applied);
            char big[32]; snprintf(big, sizeof(big), "%d", applied);
            char smallTxt[32]; snprintf(smallTxt, sizeof(smallTxt), "/ %d applied", total);
            const float rx = p.x + w;
            const ImVec2 ss = Measure(FBody, 12.5f, smallTxt);
            TextR(dl, FBody, 12.5f, ImVec2(rx, p.y + S(46)), P.mute, smallTxt);
            TextR(dl, FDispBold, 32.0f, ImVec2(rx - ss.x - S(8), p.y + S(26)), g_app.scanned ? P.text : P.faint, big);
            TickMeter(dl, ImVec2(rx - S(200), p.y + S(76)), ImVec2(rx, p.y + S(88)), total ? (float)applied / (float)total : 0.0f, 30, P.accent, P.line2);
            y += S(18);
            y += FilterBar(dl, ImVec2(p.x, y), w, all, visible) + S(16);
            return y - p.y;
        };
        TweakList("##catlist", visible, a, b, S(30), false, header);
    }

    void DebloatPage(ImVec2 a, ImVec2 b)
    {
        std::vector<int> rows;
        int selected = 0;
        for (size_t i = 0; i < g_app.rows.size(); i++)
        {
            const Row& row = g_app.rows[i];
            if (!(row.t->flags & F_APP_PICK) || row.state == State::NotApplicable) continue;
            rows.push_back((int)i);
            if (row.pending > 0) selected++;
        }

        auto header = [&](ImVec2 p, float width) {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            float y = PageTitle(dl, p, "", "Choose apps to remove",
                "Stage individual apps, then review your selection. Removal affects all users and new profiles. Reinstall removed apps through the Store or winget.",
                width);
            Text(dl, FSemi, 13.0f, ImVec2(p.x, p.y + y + S(8)), P.mute,
                 Fmt("%d selected", selected).c_str());
            return y + S(40);
        };
        TweakList("##debloat", rows, a, b, S(30), false, header);
    }

    void SearchPage(ImVec2 a, ImVec2 b)
    {
        std::string q = Lower(Trim(g_ui.search));
        std::vector<int> hits;
        for (size_t i = 0; i < g_app.rows.size(); i++)
        {
            const Tweak& t = *g_app.rows[i].t;
            if (q.empty()) break;
            std::string hay = Lower(t.name + " " + t.summary + " " + t.details + " " + t.id + " " + CatInfo(t.cat).label);
            bool found = hay.find(q) != std::string::npos;
            if (!found)
                for (const Action& act : t.apply)
                    if (Lower(act.key + " " + act.name).find(q) != std::string::npos) { found = true; break; }
            if (found) hits.push_back((int)i);
        }
        std::stable_sort(hits.begin(), hits.end(), [](int x, int y) { return g_app.rows[x].t->cat < g_app.rows[y].t->cat; });
        auto header = [&](ImVec2 p, float w) -> float {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            char t[200]; snprintf(t, sizeof(t), "\xE2\x80\x9C%s\xE2\x80\x9D", g_ui.search);
            char k[64]; snprintf(k, sizeof(k), "%zu RESULT%s", hits.size(), hits.size() == 1 ? "" : "S");
            return PageTitle(dl, p, k, t, "Matches names, descriptions, registry keys, services and package names.", w) + S(22);
        };
        TweakList("##searchlist", hits, a, b, S(30), true, header);
    }
}
