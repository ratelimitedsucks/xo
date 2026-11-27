// Modal layer: review -> progress -> summary, and undo confirmation.
#include "views.h"
#include "settings.h"
#include "sysinfo.h"
#include "ui.h"
#include "util.h"

using namespace ui;
using namespace xo;

namespace views
{
    static ImVec2 g_ca, g_cb;   // current card

    static ImDrawList* BeginCard(ImVec2 a, ImVec2 b, float w, float h)
    {
        ImGui::SetNextWindowPos(a);
        ImGui::SetNextWindowSize(ImVec2(b.x - a.x, b.y - a.y));
        ImGui::SetNextWindowFocus();
        ImGui::Begin("##modal", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                             ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float t = Anim(Id("##modalT"), 1.0f, 18.0f);
        dl->AddRectFilled(a, b, A(P.scrim, t));
        const float maxH = (b.y - a.y) - S(80);
        if (h > maxH) h = maxH;
        const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f + (1.0f - t) * S(12));
        g_ca = ImVec2(floorf(c.x - w * 0.5f), floorf(c.y - h * 0.5f));
        g_cb = ImVec2(g_ca.x + w, g_ca.y + h);
        // soft shadow
        for (int i = 1; i <= 4; i++)
            dl->AddRectFilled(ImVec2(g_ca.x - S(i * 2), g_ca.y - S(i * 2) + S(6)), ImVec2(g_cb.x + S(i * 2), g_cb.y + S(i * 2) + S(6)), IM_COL32(0, 0, 0, 14), S(8 + i * 2));
        dl->AddRectFilled(g_ca, g_cb, P.raised, S(16));
        dl->AddRect(g_ca, g_cb, P.line2, S(16), 1.0f);
        // swallow clicks on the scrim
        ImGui::SetCursorScreenPos(a);
        ImGui::SetNextItemAllowOverlap();
        ImGui::InvisibleButton("##scrim", ImVec2(b.x - a.x, b.y - a.y));
        return dl;
    }

    static void EndCard() { ImGui::End(); }

    // ---- review -------------------------------------------------------------------------------------
    static void Review(ImVec2 a, ImVec2 b)
    {
        std::vector<int> ap, rv;
        bool destructive = false, anyAdmin = false, reboot = false, explorer = false, hasAppx = false;
        for (size_t i = 0; i < g_app.rows.size(); i++)
        {
            const Row& r = g_app.rows[i];
            if (!r.pending) continue;
            (r.pending > 0 ? ap : rv).push_back((int)i);
            destructive |= r.pending > 0 && r.t->tier == Tier::Destructive;
            anyAdmin |= r.needsAdmin;
            reboot |= (r.t->flags & (F_REBOOT | F_SIGNOUT)) != 0;
            explorer |= (r.t->flags & F_EXPLORER) != 0;
            if (r.pending > 0) for (const Action& x : r.t->apply) if (x.op == Op::AppxRemove) { hasAppx = true; break; }
        }
        if (ap.empty() && rv.empty()) { g_ui.dialog = Dialog::None; return; }

        const float w = S(640);
        const float lineH = S(30);
        const float listH = std::min(S(300), lineH * (float)(ap.size() + rv.size()) + S(28) * (float)((!ap.empty()) + (!rv.empty())));
        const float optsH = S(40) * 2 + (hasAppx ? S(32) : 0) + (destructive ? S(104) : 0);
        const float h = S(104) + listH + S(20) + optsH + S(84);
        ImDrawList* dl = BeginCard(a, b, w, h);
        const float px = g_ca.x + S(28), pw = w - S(56);
        float y = g_ca.y + S(26);
        Caps(dl, ImVec2(px, y), P.accent, "REVIEW", 11.0f);
        y += S(20);
        char title[64]; snprintf(title, sizeof(title), "%d change%s", (int)(ap.size() + rv.size()), ap.size() + rv.size() == 1 ? "" : "s");
        Text(dl, FDispSemi, 26.0f, ImVec2(px, y), P.text, title);
        std::string sub;
        if (reboot) sub = "Some need a restart to finish.";
        else if (explorer) sub = "Explorer will restart to show interface changes.";
        TextR(dl, FBody, 12.5f, ImVec2(px + pw, y + S(12)), P.mute, sub.c_str());
        y += S(52);

        // list
        Hairline(dl, px, px + pw, y, P.line);
        {
            ImVec2 o = BeginScroll("##rvlist", ImVec2(px, y + 1), ImVec2(pw, listH));
            ImDrawList* ldl = ImGui::GetWindowDrawList();
            float ly = o.y + S(8);
            auto group = [&](const std::vector<int>& v, const char* label, bool apply) {
                if (v.empty()) return;
                Caps(ldl, ImVec2(o.x, ly + S(4)), P.faint, Fmt("%s  %zu", label, v.size()).c_str(), 10.0f);
                ly += S(28);
                for (int idx : v)
                {
                    const Row& r = g_app.rows[idx];
                    (apply ? CheckMark : CrossMark)(ldl, ImVec2(o.x + S(6), ly + S(9)), S(apply ? 9 : 7), apply ? P.accent : P.mute, 1.6f);
                    TextClip(ldl, FBody, 13.0f, ImVec2(o.x + S(24), ly), pw - S(220), P.text, r.t->name.c_str());
                    float tx = o.x + pw - S(8);
                    auto tag = [&](const char* l, ImU32 c) { const float tw = TagW(l); tx -= tw; Tag(ldl, ImVec2(tx, ly), l, c); tx -= S(6); };
                    if (apply && r.t->tier == Tier::Destructive) tag("RISKY", P.danger);
                    else if (apply && r.t->tier == Tier::Aggressive) tag("AGGRESSIVE", P.warn);
                    if (apply && r.oneWay) tag("ONE-WAY", P.mute);
                    ly += lineH;
                }
                ly += S(4);
            };
            group(ap, "APPLY", true);
            group(rv, "REVERT", false);
            EndScroll(ly - o.y + S(4));
        }
        y += listH + S(2);
        Hairline(dl, px, px + pw, y, P.line);
        y += S(18);

        // options
        bool rp = g_ui.applyOpt.restorePoint && anyAdmin;
        if (anyAdmin)
        {
            if (Checkbox("##rp", ImVec2(px, y), &g_ui.applyOpt.restorePoint, "Create a restore point first (recommended)")) {}
        }
        else
        {
            Text(dl, FBody, 13.0f, ImVec2(px, y), P.mute, "Only your own settings change, so no restore point is needed.");
        }
        y += S(32);
        Checkbox("##ex", ImVec2(px, y), &g_ui.applyOpt.restartExplorer, "Restart Explorer automatically when needed");
        y += S(40);
        if (hasAppx)
        {
            Checkbox("##force", ImVec2(px, y), &g_ui.applyOpt.force, "Force: close an app's running windows before removing it, then retry");
            y += S(32);
        }
        if (destructive)
        {
            const float bh = S(92);
            dl->AddRectFilled(ImVec2(px, y), ImVec2(px + pw, y + bh), A(P.danger, 0.08f), S(4));
            dl->AddRectFilled(ImVec2(px, y), ImVec2(px + S(2), y + bh), P.danger);
            Icon(dl, 14.0f, ImVec2(px + S(20), y + S(20)), P.danger, GWarning);
            TextWrap(dl, FBody, 12.5f, ImVec2(px + S(38), y + S(11)), pw - S(52), Mix(P.danger, P.text, 0.45f),
                     "Risky changes are included: they lower this PC's protection (Defender, SmartScreen, firewall, updates) or delete things that only come back with a reinstall.");
            Checkbox("##ack", ImVec2(px + S(38), y + bh - S(28)), &g_ui.ackDestructive, "I understand, apply them anyway");
            y += bh + S(12);
        }
        (void)rp;

        // buttons
        const float by = g_cb.y - S(28) - S(38);
        const bool canGo = !destructive || g_ui.ackDestructive;
        char go[48]; snprintf(go, sizeof(go), "Apply %d change%s", (int)(ap.size() + rv.size()), ap.size() + rv.size() == 1 ? "" : "s");
        const float gw = ButtonW(go) + S(16);
        if (Button("##go", ImVec2(px + pw - gw, by), ImVec2(gw, S(38)), go, 1, canGo))
        {
            ApplyOptions opt = g_ui.applyOpt;
            if (!anyAdmin) opt.restorePoint = false;
            g_app.StartApply(opt);
            g_ui.dialog = Dialog::Progress;
        }
        const float cw = ButtonW("Cancel");
        if (Button("##cancel", ImVec2(px + pw - gw - cw - S(8), by), ImVec2(cw, S(38)), "Cancel", 3)) g_ui.dialog = Dialog::None;
        EndCard();
    }

    // ---- progress -----------------------------------------------------------------------------------
    static void Progress(ImVec2 a, ImVec2 b)
    {
        const JobStatus& j = g_app.job;
        if (j.kind == JobKind::None)
        {
            g_ui.dialog = g_app.summary.valid ? Dialog::Summary : Dialog::None;
            return;
        }
        const float w = S(600), h = S(360);
        ImDrawList* dl = BeginCard(a, b, w, h);
        const float px = g_ca.x + S(28), pw = w - S(56);
        float y = g_ca.y + S(26);
        Caps(dl, ImVec2(px, y), P.accent, j.kind == JobKind::Undo ? "UNDO" : "APPLYING", 11.0f);
        y += S(20);
        char big[32];
        if (j.total > 0 && j.kind == JobKind::Apply) snprintf(big, sizeof(big), "%d / %d", std::min(j.done + 1, j.total), j.total);
        else snprintf(big, sizeof(big), "Working");
        Text(dl, FDispSemi, 26.0f, ImVec2(px, y), P.text, big);
        y += S(44);
        TextClip(dl, FBody, 13.0f, ImVec2(px, y), pw, P.dim, j.current.c_str());
        y += S(28);
        if (j.total > 0 && j.kind == JobKind::Apply)
            Bar(dl, ImVec2(px, y), ImVec2(px + pw, y + S(14)), Anim(Id("modal-progress"), (float)j.done / (float)j.total, 12), P.accent, P.line2);
        else Indeterminate(dl, ImVec2(px, y + S(5)), ImVec2(px + pw, y + S(9)), P.accent, P.line2);
        y += S(34);
        // log tail
        const float lh = S(18);
        const int n = 7;
        dl->AddRectFilled(ImVec2(px, y), ImVec2(px + pw, y + lh * n + S(16)), P.panel, S(4));
        float ly = y + S(8);
        const size_t start = g_app.log.size() > (size_t)n ? g_app.log.size() - n : 0;
        for (size_t i = start; i < g_app.log.size(); i++)
        {
            const LogLine& l = g_app.log[i];
            ImU32 c = l.level == LogLevel::Error ? P.danger : l.level == LogLevel::Warn ? P.warn : l.level == LogLevel::Ok ? P.accent : P.dim;
            TextClip(dl, FMono, 11.0f, ImVec2(px + S(10), ly), pw - S(20), c, l.text.c_str());
            ly += lh;
        }
        const float by = g_cb.y - S(28) - S(36);
        if (Button("##stop", ImVec2(px + pw - S(110), by), ImVec2(S(110), S(36)), j.cancelling ? "Stopping" : "Cancel", 0, !j.cancelling)) g_app.Cancel();
        Text(dl, FBody, 12.0f, ImVec2(px, by + S(10)), P.faint, "Cancel stops after the current step. Finished steps stay in the undo journal.");
        EndCard();
    }

    // ---- summary ------------------------------------------------------------------------------------
    static void Summary(ImVec2 a, ImVec2 b)
    {
        const ApplySummary& s = g_app.summary;
        const float w = S(600);
        const float failH = s.failures.empty() ? 0 : S(30) + std::min(S(160), S(22) * (float)s.failures.size());
        const float blockH = s.blockedByWindows.empty() ? 0 : S(30) + std::min(S(120), S(22) * (float)s.blockedByWindows.size());
        const float h = S(250) + failH + blockH + (s.restorePoint ? S(28) : 0);
        ImDrawList* dl = BeginCard(a, b, w, h);
        const float px = g_ca.x + S(28), pw = w - S(56);
        float y = g_ca.y + S(26);
        const bool ok = s.failed == 0 && !s.cancelled;
        Caps(dl, ImVec2(px, y), ok ? P.accent : P.warn, s.wasUndo ? "UNDO COMPLETE" : (s.cancelled ? "STOPPED" : ok ? "DONE" : "DONE WITH ERRORS"), 11.0f);
        y += S(20);
        std::string head;
        if (s.wasUndo) head = Fmt("%d restored", s.applied);
        else
        {
            head = Fmt("%d applied", s.applied);
            if (s.reverted) head += Fmt(", %d reverted", s.reverted);
        }
        if (s.blocked) head += Fmt(", %d blocked", s.blocked);
        if (s.failed) head += Fmt(", %d failed", s.failed);
        Text(dl, FDispSemi, 26.0f, ImVec2(px, y), P.text, head.c_str());
        y += S(48);
        if (s.restorePoint)
        {
            const std::string rp = s.restorePointOk ? "Restore point created before the changes." : "No restore point: " + s.restorePointError;
            (s.restorePointOk ? CheckMark : CrossMark)(dl, ImVec2(px + S(6), y + S(9)), S(s.restorePointOk ? 10 : 8), s.restorePointOk ? P.accent : P.warn, 1.6f);
            TextClip(dl, FBody, 13.0f, ImVec2(px + S(24), y), pw - S(24), P.dim, rp.c_str());
            y += S(28);
        }
        std::string next;
        if (s.needReboot) next = "Restart Windows to finish. Some changes only take effect after a restart.";
        else if (s.needSignout) next = "Sign out and back in to finish.";
        else if (s.needExplorer) next = "Restart Explorer to see the interface changes.";
        else if (s.wasUndo && s.skipped) next = Fmt("%d step%s could not be undone automatically; see the log.", s.skipped, s.skipped == 1 ? "" : "s");
        else if (s.blocked && !s.failed) next = "Done. A few items are protected by Windows and can't be changed here \xE2\x80\x94 see below. Everything else is recorded in Activity so you can undo it.";
        else next = "Everything is in place. Each change is recorded in Activity so you can undo it.";
        y += TextWrap(dl, FBody, 13.0f, ImVec2(px, y), pw, P.dim, next.c_str()) + S(14);
        if (!s.blockedByWindows.empty())
        {
            Caps(dl, ImVec2(px, y), P.warn, "BLOCKED BY WINDOWS", 10.0f);
            y += S(22);
            for (size_t i = 0; i < s.blockedByWindows.size() && y < g_cb.y - S(90); i++)
            {
                const std::string l = s.blockedByWindows[i].first + " \xE2\x80\x94 " + s.blockedByWindows[i].second;
                TextClip(dl, FBody, 12.5f, ImVec2(px, y), pw, P.mute, l.c_str());
                y += S(22);
            }
        }
        if (!s.failures.empty())
        {
            Caps(dl, ImVec2(px, y), P.danger, "FAILED", 10.0f);
            y += S(22);
            for (size_t i = 0; i < s.failures.size() && y < g_cb.y - S(90); i++)
            {
                const std::string l = s.failures[i].first + " \xE2\x80\x94 " + s.failures[i].second;
                TextClip(dl, FBody, 12.5f, ImVec2(px, y), pw, P.mute, l.c_str());
                y += S(22);
            }
        }
        const float by = g_cb.y - S(28) - S(38);
        if (Button("##done", ImVec2(px + pw - S(110), by), ImVec2(S(110), S(38)), "Done", 1)) g_ui.dialog = Dialog::None;
        float bx = px + pw - S(110) - S(8);
        if (s.needExplorer)
        {
            const float bw = ButtonW("Restart Explorer");
            bx -= bw;
            if (Button("##rex", ImVec2(bx, by), ImVec2(bw, S(38)), "Restart Explorer", 0, !g_app.Busy())) { g_app.StartRestartExplorer(); g_ui.dialog = Dialog::None; }
            bx -= S(8);
        }
        if (g_app.haveBefore && !g_app.demo && !s.wasUndo)
        {
            const float tw = ButtonW("Restart & test after");
            bx -= tw;
            if (Button("##rtest", ImVec2(bx, by), ImVec2(tw, S(38)), "Restart & test after", 0, !g_app.Busy()))
            {
                std::string err;
                if (!g_app.RestartForTestAfter(err)) g_app.Log(LogLevel::Error, "Restart for Test after failed: " + err);
            }
            bx -= S(8);
        }
        const float lw = ButtonW("View log");
        if (Button("##log", ImVec2(bx - lw, by), ImVec2(lw, S(38)), "View log", 3)) { g_ui.dialog = Dialog::None; Navigate(View::Activity); }
        EndCard();
    }

    // ---- undo confirm -----------------------------------------------------------------------------
    static void UndoConfirm(ImVec2 a, ImVec2 b)
    {
        const JournalSession* s = nullptr;
        for (const JournalSession& j : g_app.sessions) if (j.file == g_ui.undoFile) s = &j;
        if (!s) { g_ui.dialog = Dialog::None; return; }
        const float w = S(540), h = S(250);
        ImDrawList* dl = BeginCard(a, b, w, h);
        const float px = g_ca.x + S(28), pw = w - S(56);
        float y = g_ca.y + S(26);
        Caps(dl, ImVec2(px, y), P.accent, "UNDO", 11.0f);
        y += S(20);
        Text(dl, FDispSemi, 24.0f, ImVec2(px, y), P.text, s->title.empty() ? "Session" : s->title.c_str());
        y += S(40);
        const std::string body = Fmt("Restores the %d recorded values from %s exactly as they were. Removed apps and deleted services are listed in the log with how to get them back.",
                                     s->entries, s->stamp.c_str());
        y += TextWrap(dl, FBody, 13.0f, ImVec2(px, y), pw, P.dim, body.c_str());
        const bool needAdmin = !Sys().elevated && !g_app.demo;
        if (needAdmin) TextWrap(dl, FBody, 12.5f, ImVec2(px, y + S(12)), pw, P.warn, "System-wide values can only be restored when XO runs as administrator.");
        const float by = g_cb.y - S(28) - S(38);
        if (Button("##go", ImVec2(px + pw - S(130), by), ImVec2(S(130), S(38)), "Undo session", 1, !g_app.Busy()))
        {
            g_app.StartUndo(g_ui.undoFile);
            g_ui.dialog = Dialog::Progress;
        }
        if (Button("##no", ImVec2(px + pw - S(130) - S(98), by), ImVec2(S(90), S(38)), "Cancel", 3)) g_ui.dialog = Dialog::None;
        EndCard();
    }

    void Dialogs(ImVec2 a, ImVec2 b)
    {
        switch (g_ui.dialog)
        {
        case Dialog::Review: Review(a, b); break;
        case Dialog::Progress: Progress(a, b); break;
        case Dialog::Summary: Summary(a, b); break;
        case Dialog::UndoConfirm: UndoConfirm(a, b); break;
        case Dialog::LookConsent: LookConsent(a, b); break;
        default: break;
        }
    }
}
