// Benchmark: Test before / Test after (diagnostics diff) and the FPS stress test.
#include "views.h"
#include "settings.h"
#include "sysinfo.h"
#include "ui.h"
#include "util.h"
#include <algorithm>
#include <cmath>

using namespace ui;
using namespace xo;

namespace views
{
    static void Panel(ImDrawList* dl, ImVec2 a, ImVec2 b)
    {
        dl->AddRectFilled(a, b, P.card, S(6));
        dl->AddRect(a, b, P.line, S(6), 1.0f);
    }

    static void Spark(ImDrawList* dl, ImVec2 a, ImVec2 b, const std::vector<float>& v, ImU32 col, float vmax = 0, bool fill = true)
    {
        if (v.size() < 2) return;
        float hi = vmax;
        if (hi <= 0) for (float x : v) hi = std::max(hi, x);
        if (hi <= 0) hi = 1;
        const size_t n = v.size();
        const size_t step = std::max<size_t>(1, n / 600);
        std::vector<ImVec2> pts;
        for (size_t i = 0; i < n; i += step)
        {
            const float x = a.x + (b.x - a.x) * (float)i / (float)(n - 1);
            const float y = b.y - (b.y - a.y) * std::min(1.0f, v[i] / hi);
            pts.push_back(ImVec2(x, y));
        }
        if (fill)
            for (size_t i = 1; i < pts.size(); i++)
                dl->AddQuadFilled(pts[i - 1], pts[i], ImVec2(pts[i].x, b.y), ImVec2(pts[i - 1].x, b.y), A(col, 0.10f));
        dl->AddPolyline(pts.data(), (int)pts.size(), col, Sf(1.4f));
    }

    static const char* kModeLabels[] = { "Quick", "Standard", "Thorough" };
    static const char* kModeTime[] = { "about 1 minute", "about 3 minutes", "about 5 minutes" };

    static float ActionCard(ImDrawList* dl, ImVec2 a, float w, float h, const char* kicker, const char* title, const char* body, const char* status, ImU32 statusCol)
    {
        Panel(dl, a, ImVec2(a.x + w, a.y + h));
        const float px = a.x + S(20), pw = w - S(40);
        Caps(dl, ImVec2(px, a.y + S(18)), P.accent, kicker, 10.5f);
        Text(dl, FDispSemi, 19.0f, ImVec2(px, a.y + S(36)), P.text, title);
        const float bh = TextWrap(dl, FBody, 12.5f, ImVec2(px, a.y + S(66)), pw, P.mute, body);
        if (status && *status) TextClip(dl, FMono, 11.0f, ImVec2(px, a.y + S(74) + bh), pw, statusCol, status);
        return h;
    }

    static void DiffTable(ImDrawList* dl, float x0, float& y, float W)
    {
        const bench::Snapshot& a = g_app.benchBefore;
        const bench::Snapshot& b = g_app.benchAfter;
        auto rows = bench::Diff(a, b);
        int better = 0, worse = 0, same = 0;
        for (auto& r : rows) { better += r.v == bench::Verdict::Better; worse += r.v == bench::Verdict::Worse; same += r.v == bench::Verdict::Same; }

        // summary strip
        Panel(dl, ImVec2(x0, y), ImVec2(x0 + W, y + S(92)));
        float sx = x0 + S(24);
        auto stat = [&](int n, const char* label, ImU32 c) {
            char v[16]; snprintf(v, sizeof(v), "%d", n);
            const float vw = Measure(FDispBold, 34.0f, v).x;
            Text(dl, FDispBold, 34.0f, ImVec2(sx, y + S(16)), c, v);
            Caps(dl, ImVec2(sx + vw + S(10), y + S(36)), P.mute, label, 10.5f);
            sx += vw + S(10) + CapsW(label, 10.5f) + S(40);
        };
        stat(better, "BETTER", P.accent);
        stat(worse, "WORSE", worse ? P.danger : P.mute);
        stat(same, "NO MEASURABLE CHANGE", P.mute);
        const std::string meta = "Before " + a.stamp + (a.settled ? "" : " (not settled)") + "   \xE2\x86\x92   After " + b.stamp + (b.settled ? "" : " (not settled)");
        TextClip(dl, FMono, 11.0f, ImVec2(x0 + S(24), y + S(64)), W - S(48), P.faint, meta.c_str());
        y += S(92) + S(18);

        // grouped rows
        const float colLabel = x0 + S(20), colBefore = x0 + W * 0.46f, colAfter = x0 + W * 0.60f, colDelta = x0 + W * 0.74f;
        std::string group;
        float panelTop = y;
        auto closePanel = [&]() { if (y > panelTop) dl->AddRect(ImVec2(x0, panelTop), ImVec2(x0 + W, y), P.line, S(6), 1.0f); };
        for (size_t i = 0; i < rows.size(); i++)
        {
            const bench::DiffRow& r = rows[i];
            if (group != r.def->group)
            {
                if (!group.empty()) { closePanel(); y += S(22); }
                group = r.def->group;
                std::string g = group;
                for (char& c : g) if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
                Caps(dl, ImVec2(x0, y), P.mute, g.c_str(), 10.5f);
                Text(dl, FBody, 11.5f, ImVec2(colBefore, y - S(1)), P.faint, "Before");
                Text(dl, FBody, 11.5f, ImVec2(colAfter, y - S(1)), P.faint, "After");
                Text(dl, FBody, 11.5f, ImVec2(colDelta, y - S(1)), P.faint, "Change");
                y += S(22);
                panelTop = y;
                float gh = 0;
                for (size_t k = i; k < rows.size() && std::string(rows[k].def->group) == group; k++) gh += S(38);
                dl->AddRectFilled(ImVec2(x0, y), ImVec2(x0 + W, y + gh), P.card, S(6));
            }
            const float cy = y + S(19);
            Text(dl, FBody, 13.0f, ImVec2(colLabel, cy - S(9)), P.text, r.def->label);
            if (r.v == bench::Verdict::Unavailable)
            {
                const char* note = (r.before && !r.before->note.empty()) ? r.before->note.c_str() : (r.after && !r.after->note.empty()) ? r.after->note.c_str() : "not measured";
                TextClip(dl, FBody, 12.0f, ImVec2(colBefore, cy - S(8)), W * 0.5f, P.faint, note);
            }
            else
            {
                Text(dl, FMono, 12.0f, ImVec2(colBefore, cy - S(8)), P.dim, bench::FormatValue(*r.def, r.before->value).c_str());
                Text(dl, FMono, 12.0f, ImVec2(colAfter, cy - S(8)), P.text, bench::FormatValue(*r.def, r.after->value).c_str());
                const ImU32 vc = r.v == bench::Verdict::Better ? P.accent : r.v == bench::Verdict::Worse ? P.danger : P.faint;
                std::string d = (r.delta >= 0 ? "+" : "") + Fmt("%.*f", r.def->decimals, r.delta);
                if (fabs(r.pct) >= 0.5 && fabs(r.pct) < 10000) d += Fmt("  (%+.0f%%)", r.pct);
                Text(dl, FMono, 12.0f, ImVec2(colDelta, cy - S(8)), r.v == bench::Verdict::Same ? P.mute : vc, d.c_str());
                const char* tag = r.v == bench::Verdict::Better ? "BETTER" : r.v == bench::Verdict::Worse ? "WORSE" : "SAME";
                const float tw = TagW(tag);
                Tag(dl, ImVec2(x0 + W - S(18) - tw, cy - TagHeight() * .5f), tag, vc, r.v != bench::Verdict::Same);
            }
            y += S(38);
            const bool lastInGroup = i + 1 == rows.size() || std::string(rows[i + 1].def->group) != group;
            if (!lastInGroup) Hairline(dl, x0 + S(16), x0 + W - S(16), y - 1, P.line);
        }
        closePanel();
        y += S(16);
        TextWrap(dl, FBody, 12.0f, ImVec2(x0, y), W, P.faint,
                 "Each value is the median of the runs. A change only counts when it is bigger than the run-to-run variation and a minimum per metric, "
                 "so small wobbles are reported as no measurable change. Background numbers are measured at idle with nothing open.");
        y += S(40);
    }

    static void SnapshotTable(ImDrawList* dl, float x0, float& y, float W, const bench::Snapshot& s)
    {
        std::string group;
        for (const bench::MetricDef& d : bench::Defs())
        {
            const bench::Metric* m = s.Find(d.id);
            if (!m) continue;
            if (group != d.group)
            {
                group = d.group;
                std::string g = group;
                for (char& c : g) if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
                y += S(10);
                Caps(dl, ImVec2(x0, y), P.mute, g.c_str(), 10.5f);
                y += S(22);
            }
            Text(dl, FBody, 13.0f, ImVec2(x0 + S(4), y), P.dim, d.label);
            const std::string v = m->available ? bench::FormatValue(d, m->value) : (m->note.empty() ? "n/a" : m->note);
            TextR(dl, m->available ? FMono : FBody, 12.0f, ImVec2(x0 + W, y + S(1)), m->available ? P.text : P.faint, v.c_str());
            y += S(24);
            Hairline(dl, x0, x0 + W, y - S(4), P.line);
        }
    }

    void BenchPage(ImVec2 a, ImVec2 b)
    {
        ImVec2 o = BeginScroll("##bench", a, ImVec2(b.x - a.x, b.y - a.y));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float padX = S(36);
        const float x0 = o.x + padX, W = b.x - a.x - padX * 2 - S(6);
        float y = o.y + S(30);
        y += PageTitle(dl, ImVec2(x0, y), "BENCHMARK", "Before & after",
                       "Measure this PC, apply tweaks, measure again. XO compares background activity, memory, responsiveness, storage and a frame-rate stress test, and says plainly what did not change.",
                       std::min(W - S(320), S(700))) + S(18);
        {
            int mode = g_app.benchMode;
            if (Segmented("##mode", ImVec2(x0 + W - S(300), o.y + S(56)), S(300), S(32), &mode, kModeLabels, 3) && !g_app.Busy()) g_app.benchMode = mode;
            TextR(dl, FBody, 12.0f, ImVec2(x0 + W, o.y + S(96)), P.faint, Fmt("Each test takes %s", kModeTime[g_app.benchMode]).c_str());
        }

        const bool running = g_app.job.kind == JobKind::Bench || g_app.job.kind == JobKind::Fps;
        if (running)
        {
            const float h = S(190);
            Panel(dl, ImVec2(x0, y), ImVec2(x0 + W, y + h));
            Caps(dl, ImVec2(x0 + S(24), y + S(20)), P.accent, g_app.job.kind == JobKind::Fps ? "FPS TEST RUNNING" : "MEASURING", 11.0f);
            TextClip(dl, FSemi, 15.0f, ImVec2(x0 + S(24), y + S(42)), W * 0.55f, P.text, g_app.benchPhase.c_str());
            Text(dl, FBody, 12.5f, ImVec2(x0 + S(24), y + S(68)), P.mute, "Leave the PC alone until it finishes: anything you do shows up in the numbers.");
            if (!g_app.benchLive.empty())
            {
                const float cur = g_app.benchLive.back();
                char big[32]; snprintf(big, sizeof(big), g_app.benchLiveIsFps ? "%.0f" : "%.1f", cur);
                const float bw = TextR(dl, FDispBold, 40.0f, ImVec2(x0 + W - S(24) - S(70), y + S(20)), P.text, big);
                (void)bw;
                Text(dl, FBody, 12.5f, ImVec2(x0 + W - S(24) - S(64), y + S(42)), P.mute, g_app.benchLiveIsFps ? "FPS" : "% CPU");
                Spark(dl, ImVec2(x0 + S(24), y + S(98)), ImVec2(x0 + W - S(24), y + h - S(56)), g_app.benchLive, P.accent, g_app.benchLiveIsFps ? 0.0f : 100.0f);
            }
            if (g_app.benchProgress > 0 && g_app.benchProgress < 1) Bar(dl, ImVec2(x0 + S(24), y + h - S(34)), ImVec2(x0 + W - S(160), y + h - S(30)), g_app.benchProgress, P.accent, P.line2);
            else Indeterminate(dl, ImVec2(x0 + S(24), y + h - S(34)), ImVec2(x0 + W - S(160), y + h - S(30)), P.accent, P.line2);
            if (Button("##benchcancel", ImVec2(x0 + W - S(124), y + h - S(50)), ImVec2(S(100), S(34)), g_app.job.cancelling ? "Stopping" : "Cancel", 0, !g_app.job.cancelling)) g_app.Cancel();
            y += h + S(30);
        }
        else
        {
            const float gap = S(12), cw = (W - gap * 2) / 3.0f, ch = S(196);
            // before
            {
                const ImVec2 ca(x0, y);
                std::string st = g_app.haveBefore ? "Saved " + g_app.benchBefore.stamp : std::string("Not run yet");
                ActionCard(dl, ca, cw, ch, "STEP 1", "Test before", "Saves a snapshot of this PC as it is now, before you apply anything.", st.c_str(), g_app.haveBefore ? P.dim : P.faint);
                if (Button("##tbefore", ImVec2(ca.x + S(20), ca.y + ch - S(54)), ImVec2(cw - S(40), S(34)), g_app.haveBefore ? "Test before again" : "Test before", g_app.haveBefore ? 0 : 1, !g_app.Busy()))
                    g_app.StartBench(false);
            }
            // after
            {
                const ImVec2 ca(x0 + cw + gap, y);
                std::string st = !g_app.haveBefore ? std::string("Run Test before first") : g_app.haveAfter ? "Saved " + g_app.benchAfter.stamp : std::string("Ready");
                ActionCard(dl, ca, cw, ch, "STEP 2", "Test after", "Apply your tweaks, then restart: XO reopens after sign-in, waits for Windows to settle and measures again.", st.c_str(), P.faint);
                const float bw = (cw - S(48)) * 0.5f;
                const bool can = g_app.haveBefore && !g_app.Busy();
                if (Button("##restartafter", ImVec2(ca.x + S(20), ca.y + ch - S(54)), ImVec2(bw + S(20), S(34)), "Restart & test", g_app.haveBefore ? 1 : 0, can && !g_app.demo))
                {
                    std::string err;
                    if (!g_app.RestartForTestAfter(err)) g_app.Log(LogLevel::Error, "Restart for Test after failed: " + err);
                }
                Tooltip("Restarts Windows now. XO opens by itself after you sign in and runs Test after.");
                if (Button("##tafter", ImVec2(ca.x + S(28) + bw + S(20), ca.y + ch - S(54)), ImVec2(bw - S(28), S(34)), "Test now", 0, can))
                    g_app.StartBench(true);
            }
            // fps
            {
                const ImVec2 ca(x0 + (cw + gap) * 2, y);
                std::string st = g_app.haveFps ? Fmt("Last: %.0f FPS avg, %.0f 1%% low", g_app.benchFps.Find("fps_avg") ? g_app.benchFps.Find("fps_avg")->value : 0.0,
                                                     g_app.benchFps.Find("fps_low1") ? g_app.benchFps.Find("fps_low1")->value : 0.0)
                                               : std::string("Not run yet");
                ActionCard(dl, ca, cw, ch, "ANY TIME", "FPS test", "A 3D stress scene with a game-like CPU load. Shows average FPS, 1% and 0.1% lows and stutters.", st.c_str(), g_app.haveFps ? P.dim : P.faint);
                if (Button("##fps", ImVec2(ca.x + S(20), ca.y + ch - S(54)), ImVec2(cw - S(40), S(34)), "Run FPS test", 0, !g_app.Busy())) g_app.StartFpsTest();
            }
            y += ch + S(34);
        }

        // ---- results --------------------------------------------------------------------------
        if (g_app.haveBefore && g_app.haveAfter)
        {
            Caps(dl, ImVec2(x0, y), P.mute, "RESULT", 11.0f);
            y += S(26);
            DiffTable(dl, x0, y, W);
        }
        else if (g_app.haveBefore)
        {
            Caps(dl, ImVec2(x0, y), P.mute, "BEFORE", 11.0f);
            TextR(dl, FBody, 12.0f, ImVec2(x0 + W, y - S(2)), P.faint, "Apply tweaks, restart, then run Test after to see the difference.");
            y += S(14);
            const float colW = (W - S(40)) * 0.5f;
            float y1 = y, y2 = y;
            // two columns: split groups roughly in half
            const auto& defs = bench::Defs();
            bench::Snapshot left = g_app.benchBefore, right = g_app.benchBefore;
            left.metrics.clear(); right.metrics.clear();
            for (const bench::Metric& m : g_app.benchBefore.metrics)
            {
                const bench::MetricDef* d = bench::Def(m.id);
                if (!d) continue;
                const std::string grp = d->group;
                (grp == "Background activity" || grp == "Processes & services" ? left : right).metrics.push_back(m);
            }
            (void)defs;
            SnapshotTable(dl, x0, y1, colW, left);
            SnapshotTable(dl, x0 + colW + S(40), y2, colW, right);
            y = std::max(y1, y2) + S(30);
        }

        if (g_app.haveFps)
        {
            Caps(dl, ImVec2(x0, y), P.mute, "FPS TEST", 11.0f);
            TextR(dl, FMono, 11.0f, ImVec2(x0 + W, y - S(1)), P.faint, g_app.benchFps.stamp.c_str());
            y += S(26);
            const float h = S(210);
            Panel(dl, ImVec2(x0, y), ImVec2(x0 + W, y + h));
            float sx = x0 + S(24);
            auto big = [&](const char* id, const char* label) {
                const bench::Metric* m = g_app.benchFps.Find(id);
                const bench::MetricDef* d = bench::Def(id);
                std::string v = m && m->available ? Fmt("%.*f", d->decimals, m->value) : "-";
                const float vw = Measure(FDispBold, 34.0f, v.c_str()).x;
                Text(dl, FDispBold, 34.0f, ImVec2(sx, y + S(18)), P.text, v.c_str());
                Caps(dl, ImVec2(sx, y + S(64)), P.mute, label, 10.0f);
                sx += std::max(vw, CapsW(label, 10.0f)) + S(44);
            };
            big("fps_avg", "AVERAGE FPS");
            big("fps_low1", "1% LOW");
            big("fps_low01", "0.1% LOW");
            big("stutters", "STUTTERS / MIN");
            big("frame_jitter", "JITTER MS");
            const bench::Metric* note = g_app.benchFps.Find("fps_avg");
            if (note && !note->note.empty()) TextR(dl, FBody, 12.0f, ImVec2(x0 + W - S(24), y + S(22)), P.warn, note->note.c_str());
            Caps(dl, ImVec2(x0 + S(24), y + S(96)), P.faint, "FRAME TIMES (MS, LOWER IS SMOOTHER)", 9.5f);
            float hi = 0;
            for (float f : g_app.benchFps.frameTimes) hi = std::max(hi, f);
            Spark(dl, ImVec2(x0 + S(24), y + S(116)), ImVec2(x0 + W - S(24), y + h - S(18)), g_app.benchFps.frameTimes, P.accent, hi * 1.1f, true);
            y += h + S(14);
            TextWrap(dl, FBody, 12.0f, ImVec2(x0, y), W, P.faint,
                     "A synthetic scene rendered off-screen without vsync, so it measures how steadily this PC delivers frames, not a specific game. "
                     "Background work shows up as lower lows and more stutters; the average usually moves little.");
            y += S(40);
        }
        EndScroll(y - o.y + S(20));
    }
}
