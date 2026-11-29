// Window chrome, workspace tabs, and pending changes.
#include "views.h"
#include "settings.h"
#include "sysinfo.h"
#include "ui.h"
#include "util.h"
#include "window.h"
#include <windows.h>
#include <shellapi.h>

using namespace ui;
using namespace xo;

namespace views
{
    static const float kTitleH = 62.0f;
    static const float kTabsH = 53.0f;
    static const float kBarH = 78.0f;

    ImU32 TierColor(Tier t)
    {
        switch (t)
        {
        case Tier::Recommended: return P.dim;
        case Tier::Aggressive:  return P.warn;
        case Tier::Destructive: return P.danger;
        }
        return P.dim;
    }

    ImU32 StateColor(State s)
    {
        switch (s)
        {
        case State::Applied:
        case State::NotPresent:    return P.accent;
        case State::Partial:       return P.warn;
        case State::NotApplied:    return P.mute;
        case State::NotApplicable: return P.faint;
        default:                   return P.faint;
        }
    }

    void Navigate(View v, Category c)
    {
        g_ui.view = v;
        if (v == View::Category) g_ui.cat = c;
        g_ui.expanded = -1;
        g_ui.scrollTo = 0;
        if (v != View::Search) g_ui.search[0] = 0;
    }

    void OpenFolder(const std::wstring& dir)
    {
        EnsureDir(dir);
        ShellExecuteW(nullptr, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }

    bool RestartAsAdmin()
    {
        std::wstring args;
        std::vector<std::string> ids = g_app.PendingIds();
        if (!ids.empty())
        {
            std::string joined;
            for (auto& id : ids) { if (!joined.empty()) joined += ","; joined += id; }
            args = L"--stage " + W(joined);
        }
        if (g_ui.view == View::Category) args += L" --open " + W(std::to_string((int)g_ui.cat));
        if (g_ui.view == View::Debloat) args += L" --debloat";
        if (!RelaunchElevated(args + L" --resume-workspace")) return false;
        SaveSettings();
        if (AppWindow::Main()) AppWindow::Main()->Close();
        return true;
    }

    float PageTitle(ImDrawList* dl, ImVec2 pos, const char* kicker, const char* title, const char* blurb, float width)
    {
        float y = pos.y;
        if (kicker && *kicker) { Caps(dl, ImVec2(pos.x, y), P.accent, kicker, 11.0f); y += S(20); }
        TextClip(dl, FDispBold, 38.0f, ImVec2(pos.x - S(1), y), width, P.text, title);
        y += S(54);
        if (blurb && *blurb) y += TextWrap(dl, FBody, 13.5f, ImVec2(pos.x, y), width, P.dim, blurb) + S(4);
        return y - pos.y;
    }

    // ------------------------------------------------------------------------------------------
    static void TitleBar(AppWindow& w, ImDrawList* dl, float W)
    {
        const float th = S(kTitleH);
        w.titleH = th;
        dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, th), P.panel);
        Hairline(dl, 0, W, th - 1, P.line);

        const float tile = S(39), tileY = floorf((th - tile) * .5f);
        const ImVec2 mark(S(22), tileY);
        const ImU32 iconInk = IM_COL32(250, 250, 250, 255);
        dl->AddRectFilled(mark, ImVec2(mark.x + tile, mark.y + tile), IM_COL32(19, 19, 19, 255), S(10));
        dl->AddRect(mark, ImVec2(mark.x + tile, mark.y + tile), IM_COL32(97, 97, 97, 255), S(10));
        const float capH = S(13);
        Logo(dl, ImVec2(mark.x + (tile - capH * 2.22f) * .5f, mark.y + (tile - capH) * .5f), capH, iconInk, iconInk);
        const float brandH = Measure(FDispBold, 17, "XO Optimizer").y;
        Text(dl, FDispBold, 17, ImVec2(S(73), (th - brandH) * .5f), P.text, "XO Optimizer");

        // Search, aligned with the page column
        const bool elevated = g_app.demo || Sys().elevated;
        const char* admin = "Restart as admin";
        const char* badge = g_app.demo ? "Demo sandbox" : "Administrator";
        const float privilegeWidth = elevated ? TagW(badge, GShield) : ButtonW(admin, GShield);
        const float sx = S(226);
        const float sw = fmaxf(S(90), fminf(S(410), W - sx - S(170) - privilegeWidth)), sh = S(36);
        const ImVec2 sp(sx, floorf((th - sh) * 0.5f));
        const bool focus = g_ui.focusSearch;
        g_ui.focusSearch = false;
        if (SearchBox("search", sp, sw, sh, g_ui.search, sizeof(g_ui.search), "Find a tweak  (Ctrl+F)", focus))
        {
            if (g_ui.search[0]) { g_ui.view = View::Search; g_ui.expanded = -1; }
            else if (g_ui.view == View::Search) g_ui.view = View::Overview;
        }
        NoDrag(sp, ImVec2(sp.x + sw, sp.y + sh));

        // Window buttons
        const float bw = S(46);
        float x = W - bw * 3;
        auto chrome = [&](const char* id, ImWchar glyph, bool close, bool maxBtn) {
            const ImVec2 a(x, 0), b(x + bw, th);
            bool hov = false, held = false;
            bool pressed = Hit(id, a, ImVec2(bw, th), &hov, &held);
            ImGui::SetMouseCursor(ImGuiMouseCursor_Arrow);
            const float h = Anim(ImGui::GetItemID(), hov ? 1.0f : 0.0f, 24.0f);
            if (h > 0.01f) dl->AddRectFilled(a, b, close ? A(IM_COL32(232, 17, 35, 255), h) : A(P.text, 0.07f * h));
            Icon(dl, 10.0f, ImVec2(x + bw * 0.5f, th * 0.5f), close ? Mix(P.dim, IM_COL32(255, 255, 255, 255), h) : Mix(P.dim, P.text, h), glyph);
            if (maxBtn) w.maxBtn = RECT{ (LONG)a.x, (LONG)a.y, (LONG)b.x, (LONG)b.y };
            else NoDrag(a, b);
            x += bw;
            return pressed;
        };
        if (chrome("##min", GMinimize, false, false)) w.Minimize();
        if (chrome("##max", w.Maximized() ? GRestore : GMaximize, false, true)) w.ToggleMaximize();
        if (chrome("##close", GClose, true, false)) w.Close();

        // Privilege state
        const float rx = W - bw * 3 - S(14);
        if (elevated)
        {
            const ImVec2 p(rx - privilegeWidth, (th - TagHeight()) * .5f);
            Tag(dl, p, badge, g_app.demo ? P.warn : P.accent, true, GShield);
        }
        else
        {
            const ImVec2 p(rx - privilegeWidth, floorf((th - S(36)) * 0.5f));
            if (Button("##elev", p, ImVec2(privilegeWidth, S(36)), admin, 0, true, GShield)) RestartAsAdmin();
            Tooltip("XO is running without administrator rights. It can scan and change your own settings, but system-wide changes need it to restart as administrator (Windows will ask).");
            NoDrag(p, ImVec2(p.x + privilegeWidth, p.y + S(36)));
        }
    }

    // ------------------------------------------------------------------------------------------
    static void WorkspaceTabs(ImDrawList* dl, float w)
    {
        const float y = S(kTitleH);
        const ImVec2 bottom(w, y + S(kTabsH));
        dl->AddRectFilled(ImVec2(0, y), bottom, P.panel);
        Hairline(dl, 0, w, bottom.y - 1, P.line);

        struct Destination { const char* id; const char* label; View view; };
        static constexpr Destination tabs[] = {
            { "ov", "Home", View::Overview },
            { "tune", "Tune", View::Category },
            { "db", "Debloat", View::Debloat },
            { "lk", "Appearance", View::Look },
            { "pv", "Preview", View::Preview },
            { "bn", "Benchmark", View::Bench },
            { "tk", "Toolkit", View::Toolkit },
            { "ac", "History", View::Activity },
            { "st", "Settings", View::Settings },
        };
        const float margin = S(22);
        const float step = (w - margin * 2) / (float)std::size(tabs);
        const float labelSize = step >= S(100) ? 14.f : 12.f;
        float x = margin;
        for (const Destination& tab : tabs)
        {
            ImGui::PushID(tab.id);
            const ImVec2 pos(x + S(2), y + S(7));
            bool hovered = false;
            if (Hit("##workspace", pos, ImVec2(step - S(4), S(38)), &hovered))
                Navigate(tab.view, tab.view == View::Category ? g_ui.cat : Category::Privacy);
            Mark(std::string("nav:") + tab.id);
            const bool active = g_ui.view == tab.view;
            const float weight = Anim(ImGui::GetItemID(), active ? 1.0f : hovered ? .45f : 0.0f, 22);
            if (weight > .01f)
                dl->AddRectFilled(pos, ImVec2(pos.x + step - S(4), pos.y + S(38)), A(P.accent, .11f * weight), S(9));
            const float labelW = Measure(FSemi, labelSize, tab.label).x;
            const ImU32 ink = Mix(P.dim, P.accent, weight);
            if (labelW <= step - S(12))
                TextC(dl, FSemi, labelSize, ImVec2(x + step * .5f, pos.y + S(19)), ink, tab.label);
            else
                TextClip(dl, FSemi, labelSize, ImVec2(x + S(6), pos.y + (S(38) - Measure(FSemi, labelSize, tab.label).y) * .5f),
                         step - S(12), ink, tab.label);
            x += step;
            ImGui::PopID();
        }
    }

    // ------------------------------------------------------------------------------------------
    static void ActionBar(ImDrawList* dl, ImVec2 a, ImVec2 b)
    {
        const float h = b.y - a.y;
        if (h < 2) return;
        dl->AddRectFilled(a, b, P.panel);
        Hairline(dl, a.x, b.x, a.y, P.line2);
        const float cy = a.y + S(kBarH) * 0.5f;
        dl->AddRectFilledMultiColor(a, ImVec2(b.x, a.y + S(3)), A(P.accent, .75f), A(P.accent, .10f), A(P.accent, .10f), A(P.accent, .75f));
        const float px = S(36);

        const JobStatus& j = g_app.job;
        if (j.kind == JobKind::Apply || j.kind == JobKind::Undo || j.kind == JobKind::Explorer)
        {
            char t[256];
            if (j.kind == JobKind::Apply) snprintf(t, sizeof(t), "Applying %d of %d", j.done + (j.done < j.total ? 1 : 0), j.total);
            else snprintf(t, sizeof(t), "%s", j.kind == JobKind::Undo ? "Undoing" : "Working");
            Text(dl, FDispSemi, 15.0f, ImVec2(a.x + px, cy - S(18)), P.text, t);
            TextClip(dl, FBody, 12.5f, ImVec2(a.x + px, cy + S(2)), S(360), P.dim, j.current.c_str());
            const float bx0 = a.x + px, bx1 = b.x - px - S(120);
            if (bx1 > bx0)
            {
                if (j.total > 0 && j.kind == JobKind::Apply) Bar(dl, ImVec2(bx0, cy + S(23)), ImVec2(bx1, cy + S(31)), Anim(Id("apply-progress"), (float)j.done / (float)j.total, 12.0f), P.accent, P.line2);
                else Indeterminate(dl, ImVec2(bx0, cy + S(23)), ImVec2(bx1, cy + S(31)), P.accent, P.line2);
            }
            if (Button("##cancel", ImVec2(b.x - px - S(100), cy - S(17)), ImVec2(S(100), S(34)), j.cancelling ? "Stopping" : "Cancel", 0, !j.cancelling)) g_app.Cancel();
            return;
        }

        const int n = g_app.PendingCount();
        const int na = g_app.PendingApply(), nr = g_app.PendingRevert();
        char num[16]; snprintf(num, sizeof(num), "%d", n);
        const ImVec2 ns = Measure(FDispBold, 28.0f, num);
        Text(dl, FDispBold, 28.0f, ImVec2(a.x + px, cy - ns.y * 0.5f - S(1)), P.accent, num);
        const float tx = a.x + px + ns.x + S(12);
        Text(dl, FSemi, 14.0f, ImVec2(tx, cy - S(18)), P.text, n == 1 ? "change ready" : "changes ready");
        std::string sub;
        if (na) sub += Fmt("%d to apply", na);
        if (nr) sub += (sub.empty() ? "" : "  \xC2\xB7  ") + Fmt("%d to revert", nr);
        const bool needAdmin = g_app.PendingNeedsAdmin() && !Sys().elevated && !g_app.demo;
        if (needAdmin) sub += "  \xC2\xB7  needs administrator";
        if (g_app.PendingHasDestructive()) sub += "  \xC2\xB7  includes risky changes";

        const char* primary = needAdmin ? "Restart as admin to apply" : "Review & apply";
        const float pw = ButtonW(primary, needAdmin ? GShield : 0) + S(8);
        const ImVec2 pp(b.x - px - pw, cy - S(18));
        if (Button("##apply", pp, ImVec2(pw, S(36)), primary, 1, true, needAdmin ? GShield : 0))
        {
            if (needAdmin) RestartAsAdmin();
            else { g_ui.dialog = Dialog::Review; g_ui.ackDestructive = false; g_ui.applyOpt.restorePoint = g_set.restorePoint; g_ui.applyOpt.restartExplorer = g_set.autoExplorer; }
        }
        const float dw = ButtonW("Discard");
        TextClip(dl, FBody, 12.5f, ImVec2(tx, cy + S(1)), pp.x - dw - tx - S(16), needAdmin ? P.warn : P.dim, sub.c_str());
        if (Button("##discard", ImVec2(pp.x - dw - S(8), cy - S(18)), ImVec2(dw, S(36)), "Discard", 3)) g_app.ClearPending();
    }

    // ------------------------------------------------------------------------------------------
    void DrawStartup(AppWindow& w, StartupState state, float elapsed, Startup* startup)
    {
        ApplyTheme();
        BeginFrame(w);
        g_app.Pump();
        const ImVec2 display = ImGui::GetIO().DisplaySize;
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(display);
        ImGui::Begin("##startup", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                    ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(ImVec2(0, 0), display, P.bg);
        w.titleH = S(50);
        w.maxBtn = RECT{};
        const ImVec2 close(display.x - S(54), S(9));
        const ImVec2 closeSize(S(42), S(31));
        NoDrag(close, ImVec2(close.x + closeSize.x, close.y + closeSize.y));
        if (Button("##startup-close", close, closeSize, "", 0, startup != nullptr, GClose)) w.Close();

        const float width = fminf(S(512), display.x - S(40));
        const float x = floorf((display.x - width) * 0.5f);
        const float y = floorf((display.y - S(252)) * 0.46f);
        const float reveal = MotionEnabled() ? fminf(elapsed / 0.50f, 1.f) : 1.f;
        const float lift = S(12) * (1 - reveal) * (1 - reveal);
        const ImVec2 a(x, y + lift), b(x + width, y + lift + S(252));
        dl->AddRectFilled(a, b, A(P.card, reveal), S(23));
        dl->AddRect(a, b, A(P.line, reveal), S(23));
        const float cap = S(38);
        const ImVec2 mark(x + (width - cap * 2.22f) * .5f, a.y + S(34));
        Logo(dl, mark, cap, A(P.accent, reveal), A(P.text, reveal));
        const auto center = [&](int font, float size, float top, ImU32 color, const char* label) {
            const float labelWidth = Measure(font, size, label).x;
            TextClip(dl, font, size, ImVec2(x + fmaxf(S(16), (width - labelWidth) / 2), top),
                     width - S(32), A(color, reveal), label);
        };
        center(FDispBold, 25, a.y + S(91), P.text, "XO Optimizer");
        center(FBody, 14, a.y + S(137), P.dim, Startup::Message(state));
        const ImVec2 track(x + S(38), a.y + S(179)), end(x + width - S(38), a.y + S(184));
        if (state == StartupState::Checking || state == StartupState::Preparing || state == StartupState::AwaitingStart)
            Indeterminate(dl, track, end, A(P.accent, reveal), A(P.line2, reveal));
        else if (Startup::Finished(state))
            Bar(dl, track, end, 1.f, A(P.accent, reveal), A(P.line2, reveal));

        if (startup && state == StartupState::AwaitingStart && reveal >= 1.f)
            startup->CheckAsAdmin();
        if (startup && state == StartupState::NeedsAdmin)
        {
            const float adminW = ButtonW("Check as administrator", GShield) + S(10);
            const float openW = ButtonW("Open XO");
            const float left = x + (width - adminW - openW - S(8)) * .5f;
            if (Button("##startup-admin", ImVec2(left, a.y + S(188)), ImVec2(adminW, S(36)),
                       "Check as administrator", 1, true, GShield)) startup->CheckAsAdmin();
            if (Button("##startup-skip", ImVec2(left + adminW + S(8), a.y + S(188)), ImVec2(openW, S(36)),
                       "Open XO", 0)) startup->Skip();
        }
        else if (startup && state == StartupState::Checking && elapsed > 2.f)
        {
            const float bw = ButtonW("Open XO");
            if (Button("##startup-skip", ImVec2(x + (width - bw) * .5f, a.y + S(199)),
                       ImVec2(bw, S(32)), "Open XO", 0)) startup->Skip();
        }
        ImGui::End();
        w.RequestFrames(2);
    }

    void DrawFrame(AppWindow& w)
    {
        ApplyTheme();
        BeginFrame(w);
        g_app.Pump();

        ImGuiIO& io = ImGui::GetIO();
        const float W = io.DisplaySize.x, H = io.DisplaySize.y;
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(ImVec2(W, H));
        ImGui::Begin("##root", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                            ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse |
                                            ImGuiWindowFlags_NoBackground);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), P.bg);

        TitleBar(w, dl, W);
        WorkspaceTabs(dl, W);
        const float top = S(kTitleH + kTabsH);
        if (g_app.Busy())
        {
            const ImVec2 a(0, top - S(4)), b(W, top);
            const JobStatus& job = g_app.job;
            const float progress = job.kind == JobKind::Look ? g_app.lookProgress :
                job.kind == JobKind::Bench || job.kind == JobKind::Fps ? g_app.benchProgress :
                job.total > 0 ? (float)job.done / job.total : 0.0f;
            if (progress > 0.0f) Bar(dl, a, b, Anim(Id("header-progress"), progress, 16), P.accent, P.panel);
            else
            {
                Anim(Id("header-progress"), 0, 32);
                Indeterminate(dl, a, b, P.accent, P.panel);
            }
        }

        const bool showBar = g_app.PendingCount() > 0 || g_app.job.kind == JobKind::Apply || g_app.job.kind == JobKind::Undo || g_app.job.kind == JobKind::Explorer;
        const float barT = Anim(Id("##barT"), showBar ? 1.0f : 0.0f, 16.0f);
        const float barH = floorf(S(kBarH) * barT);
        const ImVec2 ca(0, top), cb(W, H - barH);

        dl->PushClipRect(ca, ImVec2(W, H), true);
        switch (g_ui.view)
        {
        case View::Overview: Overview(ca, cb); break;
        case View::Category: CategoryPage(ca, cb); break;
        case View::Search:   SearchPage(ca, cb); break;
        case View::Toolkit:  Toolkit(ca, cb); break;
        case View::Preview:  Preview(ca, cb); break;
        case View::Activity: Activity(ca, cb); break;
        case View::Settings: SettingsPage(ca, cb); break;
        case View::Bench:    BenchPage(ca, cb); break;
        case View::Look:     LookPage(ca, cb); break;
        case View::Debloat:  DebloatPage(ca, cb); break;
        }
        static View lastView = g_ui.view;
        static Category lastCategory = g_ui.cat;
        static double started = -1;
        if (lastView != g_ui.view || (g_ui.view == View::Category && lastCategory != g_ui.cat))
        {
            lastView = g_ui.view;
            lastCategory = g_ui.cat;
            started = ImGui::GetTime();
        }
        if (MotionEnabled() && started >= 0)
        {
            const float remaining = 1.0f - (float)((ImGui::GetTime() - started) / 0.20);
            if (remaining > 0)
            {
                ImDrawList* foreground = ImGui::GetForegroundDrawList();
                foreground->AddRectFilled(ca, cb, A(P.bg, 0.36f * remaining * remaining));
                w.RequestFrames(2);
            }
        }
        dl->PopClipRect();
        if (barH > 0.5f) ActionBar(ImGui::GetWindowDrawList(), ImVec2(0, H - barH), ImVec2(W, H - barH + S(kBarH)));
        ImGui::End();

        if (g_ui.dialog != Dialog::None) Dialogs(ImVec2(0, 0), ImVec2(W, H));

        // Keyboard: Esc closes dialogs / clears search
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        {
            if (g_ui.dialog != Dialog::None && g_ui.dialog != Dialog::Progress && !g_app.Busy()) g_ui.dialog = Dialog::None;
            else if (g_ui.view == View::Search) { g_ui.search[0] = 0; g_ui.view = View::Overview; }
        }
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_F, false)) { g_ui.focusSearch = true; w.RequestFrames(3); }
        if (g_app.Busy()) w.RequestFrames(2);
    }
}
