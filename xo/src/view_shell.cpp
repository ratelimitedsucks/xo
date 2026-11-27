// The window frame: title bar, sidebar, page area, pending-changes bar, modal layer.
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
    static const float kTitleH = 48.0f;
    static const float kSideW = 236.0f;
    static const float kBarH = 68.0f;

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
        g_ui.cat = c;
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
        if (!RelaunchElevated(args)) return false;   // the user said no at the UAC prompt
        SaveSettings();
        if (AppWindow::Main()) AppWindow::Main()->Close();
        return true;
    }

    float PageTitle(ImDrawList* dl, ImVec2 pos, const char* kicker, const char* title, const char* blurb, float width)
    {
        float y = pos.y;
        if (kicker && *kicker) { Caps(dl, ImVec2(pos.x, y), P.accent, kicker, 11.0f); y += S(20); }
        Text(dl, FDispSemi, 30.0f, ImVec2(pos.x - S(1), y), P.text, title);
        y += S(40);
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

        // Mark + wordmark
        const float mh = S(15);
        Logo(dl, ImVec2(S(22), floorf((th - mh) * 0.5f)), mh, P.accent, P.text);
        Caps(dl, ImVec2(S(22) + mh * 2.22f + S(12), floorf(th * 0.5f - S(7))), P.mute, "OPTIMIZER", 11.0f);

        // Search, aligned with the page column
        const float sx = S(kSideW) + S(36);
        const float sw = S(340), sh = S(30);
        const ImVec2 sp(sx, floorf((th - sh) * 0.5f));
        const bool focus = g_ui.focusSearch;
        g_ui.focusSearch = false;
        if (SearchBox("search", sp, sw, sh, g_ui.search, sizeof(g_ui.search), "Search tweaks, settings, services   (Ctrl+F)", focus))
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
        float rx = W - bw * 3 - S(14);
        const bool elevated = g_app.demo || Sys().elevated;
        if (elevated)
        {
            const char* label = g_app.demo ? "DEMO \xC2\xB7 SANDBOXED" : "ADMINISTRATOR";
            const float tw = TagW(label) + S(20);
            const ImVec2 p(rx - tw, floorf((th - S(18)) * 0.5f));
            Icon(dl, 11.0f, ImVec2(p.x + S(7), p.y + S(9)), g_app.demo ? P.warn : P.accent, GShield);
            Tag(dl, ImVec2(p.x + S(20), p.y), label, g_app.demo ? P.warn : P.accent);
        }
        else
        {
            const char* label = "Restart as administrator";
            const float bw2 = ButtonW(label, GShield);
            const ImVec2 p(rx - bw2, floorf((th - S(30)) * 0.5f));
            if (Button("##elev", p, ImVec2(bw2, S(30)), label, 0, true, GShield)) RestartAsAdmin();
            Tooltip("XO is running without administrator rights. It can scan and change your own settings, but system-wide changes need it to restart as administrator (Windows will ask).");
            NoDrag(p, ImVec2(p.x + bw2, p.y + S(30)));
            rx = p.x - S(12);
            const float tw = TagW("READ-ONLY");
            Tag(dl, ImVec2(rx - tw, floorf((th - S(18)) * 0.5f)), "READ-ONLY", P.mute);
        }
    }

    // ------------------------------------------------------------------------------------------
    static bool NavItem(ImDrawList* dl, const char* id, ImVec2 pos, float w, float h, bool sel, const char* num, ImWchar glyph,
                        const char* label, const char* right)
    {
        bool hov = false;
        bool pressed = Hit(id, pos, ImVec2(w, h), &hov);
        Mark(std::string("nav:") + (id + 2));
        const ImGuiID aid = ImGui::GetItemID();
        const float s = Anim(aid, sel ? 1.0f : 0.0f, 22.0f);
        const float hv = Anim(aid + 1, hov ? 1.0f : 0.0f, 22.0f);
        const ImVec2 b(pos.x + w, pos.y + h);
        if (s > 0.01f || hv > 0.01f) dl->AddRectFilled(pos, b, A(P.text, 0.035f * hv + 0.055f * s), S(4));
        if (s > 0.01f) dl->AddRectFilled(ImVec2(pos.x, pos.y + S(7)), ImVec2(pos.x + S(2), b.y - S(7)), A(P.accent, s), S(1));
        const float cy = pos.y + h * 0.5f;
        const ImU32 tc = Mix(Mix(P.dim, P.text, hv), P.text, s);
        float x = pos.x + S(14);
        if (num)
        {
            const ImVec2 ns = Measure(FMono, 11.5f, num);
            Text(dl, FMono, 11.5f, ImVec2(x, cy - ns.y * 0.5f), Mix(P.faint, P.accent, s), num);
            x += S(26);
        }
        else if (glyph)
        {
            Icon(dl, 13.0f, ImVec2(x + S(6), cy), Mix(P.mute, P.accent, s), glyph);
            x += S(26);
        }
        const ImVec2 ls = Measure(s > 0.5f ? FSemi : FBody, 13.5f, label);
        Text(dl, s > 0.5f ? FSemi : FBody, 13.5f, ImVec2(x, cy - ls.y * 0.5f - S(1)), tc, label);
        if (right && *right)
        {
            const ImVec2 rs = Measure(FMono, 11.0f, right);
            Text(dl, FMono, 11.0f, ImVec2(b.x - S(12) - rs.x, cy - rs.y * 0.5f), Mix(P.faint, P.mute, hv + s), right);
        }
        return pressed;
    }

    static void Sidebar(ImDrawList* dl, ImVec2 a, ImVec2 b)
    {
        dl->AddRectFilled(a, b, P.panel);
        VLine(dl, b.x - 1, a.y, b.y, P.line);
        const float statusH = S(78);
        ImVec2 o = BeginScroll("##side", a, ImVec2(b.x - a.x - 1, b.y - a.y - statusH));
        ImDrawList* sdl = ImGui::GetWindowDrawList();
        const float pad = S(12), iw = b.x - a.x - pad * 2 - 1, ih = S(30);
        float y = o.y + S(14);
        char right[32];

        snprintf(right, sizeof(right), "%d%%", g_app.Score());
        if (NavItem(sdl, "##ov", ImVec2(o.x + pad, y), iw, ih, g_ui.view == View::Overview, nullptr, GHome, "Overview", g_app.scanned ? right : ""))
            Navigate(View::Overview);
        y += ih + S(12);

        Caps(sdl, ImVec2(o.x + pad + S(14), y), P.faint, "TWEAKS", 10.5f);
        y += S(20);
        for (int c = 0; c < (int)Category::Count; c++)
        {
            int applied = 0;
            int total = g_app.CountIn((Category)c, &applied);
            char num[8]; snprintf(num, sizeof(num), "%02d", c + 1);
            if (g_app.scanned) snprintf(right, sizeof(right), "%d/%d", applied, total);
            else snprintf(right, sizeof(right), "%d", total);
            char id[16]; snprintf(id, sizeof(id), "##cat%d", c);
            const bool sel = g_ui.view == View::Category && g_ui.cat == (Category)c;
            if (NavItem(sdl, id, ImVec2(o.x + pad, y), iw, ih, sel, num, 0, CatInfo((Category)c).label, right))
                Navigate(View::Category, (Category)c);
            y += ih;
        }
        y += S(12);
        Caps(sdl, ImVec2(o.x + pad + S(14), y), P.faint, "TOOLS", 10.5f);
        y += S(20);
        if (NavItem(sdl, "##db", ImVec2(o.x + pad, y), iw, ih, g_ui.view == View::Debloat, nullptr, GToolkit, "Debloat", ""))
            Navigate(View::Debloat);
        y += ih;
        int toolkitN = 0;
        for (const Row& r : g_app.rows) toolkitN += (r.t->flags & F_TOOLKIT) != 0;
        snprintf(right, sizeof(right), "%d", toolkitN);
        if (NavItem(sdl, "##tk", ImVec2(o.x + pad, y), iw, ih, g_ui.view == View::Toolkit, nullptr, GToolkit, "Toolkit", right)) Navigate(View::Toolkit);
        y += ih;
        {
            int lk = 0;
            for (const auto& s : g_app.lookState) lk += s.status == look::Status::Configured || s.status == look::Status::Installed;
            if (NavItem(sdl, "##lk", ImVec2(o.x + pad, y), iw, ih, g_ui.view == View::Look, nullptr, GPaint, "X-Lite look", Fmt("%d/%d", lk, (int)look::Comp::Count).c_str()))
                Navigate(View::Look);
            y += ih;
        }
        if (NavItem(sdl, "##pv", ImVec2(o.x + pad, y), iw, ih, g_ui.view == View::Preview, nullptr, GView, "Desktop preview", "")) Navigate(View::Preview);
        y += ih;
        if (NavItem(sdl, "##bn", ImVec2(o.x + pad, y), iw, ih, g_ui.view == View::Bench, nullptr, GSpeed, "Benchmark",
                    g_app.haveBefore && g_app.haveAfter ? "diff" : g_app.haveBefore ? "1/2" : "")) Navigate(View::Bench);
        y += ih;
        snprintf(right, sizeof(right), "%zu", g_app.sessions.size());
        if (NavItem(sdl, "##ac", ImVec2(o.x + pad, y), iw, ih, g_ui.view == View::Activity, nullptr, GHistory, "Activity & undo", g_app.sessions.empty() ? "" : right)) Navigate(View::Activity);
        y += ih;
        if (NavItem(sdl, "##st", ImVec2(o.x + pad, y), iw, ih, g_ui.view == View::Settings, nullptr, GSettings, "Settings", "")) Navigate(View::Settings);
        y += ih + S(12);
        EndScroll(y - o.y);

        // Status block
        const float sy = b.y - statusH;
        Hairline(dl, a.x, b.x - 1, sy, P.line);
        float x = a.x + S(24);
        float yy = sy + S(14);
        Caps(dl, ImVec2(x, yy), P.faint, "THIS PC", 10.0f);
        yy += S(17);
        std::string os = g_app.demo ? "Windows 11 Pro 25H2 (demo)" : (Sys().product + (Sys().displayVersion.empty() ? "" : " " + Sys().displayVersion));
        TextClip(dl, FBody, 12.5f, ImVec2(x, yy), b.x - a.x - S(48), P.dim, os.c_str());
        yy += S(19);
        if (g_app.job.kind == JobKind::Scan)
        {
            Spinner(dl, ImVec2(x + S(5), yy + S(8)), S(5), P.accent);
            Text(dl, FBody, 12.0f, ImVec2(x + S(16), yy), P.mute, "Scanning\xE2\x80\xA6");
        }
        else
        {
            std::string st = g_app.scanned ? "Scanned " + g_app.scanStamp.substr(11, 5) : std::string("Not scanned");
            if (!g_app.demo) st += Fmt("  \xC2\xB7  build %u", Sys().build);
            else st += "  \xC2\xB7  build 26200";
            TextClip(dl, FMono, 11.0f, ImVec2(x, yy + S(1)), b.x - x - S(44), P.mute, st.c_str());
            if (IconButton("##rescan", ImVec2(b.x - S(26), yy + S(7)), 24, GRefresh, 0, 11.0f) && !g_app.Busy()) g_app.StartScan();
            Tooltip("Scan again");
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
        const float px = S(36);

        const JobStatus& j = g_app.job;
        if (j.kind == JobKind::Apply || j.kind == JobKind::Undo || j.kind == JobKind::Explorer)
        {
            char t[256];
            if (j.kind == JobKind::Apply) snprintf(t, sizeof(t), "Applying %d of %d", j.done + (j.done < j.total ? 1 : 0), j.total);
            else snprintf(t, sizeof(t), "%s", j.kind == JobKind::Undo ? "Undoing" : "Working");
            Text(dl, FDispSemi, 15.0f, ImVec2(a.x + px, cy - S(18)), P.text, t);
            TextClip(dl, FBody, 12.5f, ImVec2(a.x + px, cy + S(2)), S(360), P.dim, j.current.c_str());
            const float bx0 = a.x + px + S(380), bx1 = b.x - px - S(120);
            if (bx1 > bx0)
            {
                if (j.total > 0 && j.kind == JobKind::Apply) Bar(dl, ImVec2(bx0, cy - S(2)), ImVec2(bx1, cy + S(2)), (float)j.done / (float)j.total, P.accent, P.line2);
                else Indeterminate(dl, ImVec2(bx0, cy - S(2)), ImVec2(bx1, cy + S(2)), P.accent, P.line2);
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
        Text(dl, FBody, 12.5f, ImVec2(tx, cy + S(1)), needAdmin ? P.warn : P.dim, sub.c_str());

        const char* primary = needAdmin ? "Restart as admin to apply" : "Review & apply";
        const float pw = ButtonW(primary, needAdmin ? GShield : 0) + S(8);
        const ImVec2 pp(b.x - px - pw, cy - S(18));
        if (Button("##apply", pp, ImVec2(pw, S(36)), primary, 1, true, needAdmin ? GShield : 0))
        {
            if (needAdmin) RestartAsAdmin();
            else { g_ui.dialog = Dialog::Review; g_ui.ackDestructive = false; g_ui.applyOpt.restorePoint = g_set.restorePoint; g_ui.applyOpt.restartExplorer = g_set.autoExplorer; }
        }
        const float dw = ButtonW("Discard");
        if (Button("##discard", ImVec2(pp.x - dw - S(8), cy - S(18)), ImVec2(dw, S(36)), "Discard", 3)) g_app.ClearPending();
    }

    // ------------------------------------------------------------------------------------------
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
        const float top = S(kTitleH);
        Sidebar(dl, ImVec2(0, top), ImVec2(S(kSideW), H));

        const bool showBar = g_app.PendingCount() > 0 || g_app.job.kind == JobKind::Apply || g_app.job.kind == JobKind::Undo || g_app.job.kind == JobKind::Explorer;
        const float barT = Anim(Id("##barT"), showBar ? 1.0f : 0.0f, 16.0f);
        const float barH = floorf(S(kBarH) * barT);
        const ImVec2 ca(S(kSideW), top), cb(W, H - barH);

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
        if (barH > 0.5f) ActionBar(ImGui::GetWindowDrawList(), ImVec2(S(kSideW), H - barH), ImVec2(W, H - barH + S(kBarH)));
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
