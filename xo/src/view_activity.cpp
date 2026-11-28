// Activity: undo sessions (journal) + live log.
#include "views.h"
#include "ui.h"
#include "util.h"
#include <windows.h>

using namespace ui;
using namespace xo;

namespace views
{
    static void CopyToClipboard(const std::string& s)
    {
        if (!OpenClipboard(nullptr)) return;
        EmptyClipboard();
        std::wstring w = W(s);
        HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (w.size() + 1) * sizeof(wchar_t));
        if (h)
        {
            memcpy(GlobalLock(h), w.c_str(), (w.size() + 1) * sizeof(wchar_t));
            GlobalUnlock(h);
            SetClipboardData(CF_UNICODETEXT, h);
        }
        CloseClipboard();
    }

    void Activity(ImVec2 a, ImVec2 b)
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float padX = S(36);
        const float x0 = a.x + padX, W = b.x - a.x - padX * 2;
        float y = a.y + S(30);
        y += PageTitle(dl, ImVec2(x0, y), "", "History & undo",
                       "Review recent changes, restore recorded settings, and see what XO did.", W) + S(22);

        const float leftW = std::min(S(400), W * 0.42f);
        const float gap = S(16);
        const float bottom = b.y - S(28);

        // ---- sessions -------------------------------------------------------------------------------
        const float toolbarY = y, toolbarH = S(32);
        Text(dl, FSemi, 15, ImVec2(x0, toolbarY + (toolbarH - Measure(FSemi, 15, "Sessions").y) * .5f), P.text, "Sessions");
        if (IconButton("##openj", ImVec2(x0 + leftW - S(16), toolbarY + toolbarH * .5f), 32, GFolder, 0, 13)) OpenFolder(g_app.journalDir);
        Tooltip("Open the journal folder");
        const float listTop = toolbarY + toolbarH + S(9);
        dl->AddRectFilled(ImVec2(x0, listTop), ImVec2(x0 + leftW, bottom), P.card, S(6));
        dl->AddRect(ImVec2(x0, listTop), ImVec2(x0 + leftW, bottom), P.line, S(6), 1.0f);
        {
            ImVec2 o = BeginScroll("##sessions", ImVec2(x0 + 1, listTop + 1), ImVec2(leftW - 2, bottom - listTop - 2));
            ImDrawList* sdl = ImGui::GetWindowDrawList();
            float sy = o.y;
            if (g_app.sessions.empty())
            {
                Text(sdl, FSemi, 14, ImVec2(o.x + S(18), sy + S(18)), P.text, "No sessions yet");
                TextWrap(sdl, FBody, 13.5f, ImVec2(o.x + S(18), sy + S(45)), leftW - S(36), P.dim,
                         "Applied changes appear here with their undo options.");
                sy += S(80);
            }
            for (size_t i = 0; i < g_app.sessions.size(); i++)
            {
                const JournalSession& s = g_app.sessions[i];
                ImGui::PushID((int)i);
                const float h = S(66);
                const float px = o.x + S(18);
                TextClip(sdl, FSemi, 13.5f, ImVec2(px, sy + S(13)), leftW - S(128), s.undone ? P.mute : P.text, s.title.empty() ? "Session" : s.title.c_str());
                std::string sub = s.stamp + Fmt("  \xC2\xB7  %d tweak%s  \xC2\xB7  %d record%s", s.tweaks, s.tweaks == 1 ? "" : "s", s.entries, s.entries == 1 ? "" : "s");
                TextClip(sdl, FMono, 11.0f, ImVec2(px, sy + S(36)), leftW - S(130), P.mute, sub.c_str());
                if (s.undone) Tag(sdl, ImVec2(o.x + leftW - S(18) - TagW("UNDONE"), sy + S(22)), "UNDONE", P.mute);
                else if (Button("##undo", ImVec2(o.x + leftW - S(96), sy + S(16)), ImVec2(S(78), S(32)), "Undo", 0, !g_app.Busy(), GUndo))
                {
                    g_ui.undoFile = s.file;
                    g_ui.dialog = Dialog::UndoConfirm;
                }
                if (i + 1 < g_app.sessions.size()) Hairline(sdl, px, o.x + leftW - S(18), sy + h - 1, P.line);
                sy += h;
                ImGui::PopID();
            }
            EndScroll(sy - o.y + S(8));
        }

        // ---- log ----------------------------------------------------------------------------------
        const float lx = x0 + leftW + gap, lw = W - leftW - gap;
        const float labelY = toolbarY + (toolbarH - Measure(FSemi, 15, "Log").y) * .5f;
        Text(dl, FSemi, 15, ImVec2(lx, labelY), P.text, "Log");
        {
            float rx = lx + lw;
            const float bw = ButtonW("Clear");
            rx -= bw;
            if (Button("##clear", ImVec2(rx, toolbarY), ImVec2(bw, toolbarH), "Clear", 3)) g_app.log.clear();
            const float cw = ButtonW("Copy");
            rx -= cw + S(4);
            if (Button("##copy", ImVec2(rx, toolbarY), ImVec2(cw, toolbarH), "Copy", 3))
            {
                std::string all;
                for (const LogLine& l : g_app.log) all += l.time + "  " + l.text + "\r\n";
                CopyToClipboard(all);
            }
            int problems = 0;
            for (const LogLine& l : g_app.log) problems += l.level == LogLevel::Warn || l.level == LogLevel::Error;
            float px = lx + Measure(FSemi, 15, "Log").x + S(14);
            if (Pill("##la", ImVec2(px, toolbarY + S(2)), "All", g_ui.logFilter == 0)) g_ui.logFilter = 0;
            px += PillW("All") + S(6);
            if (Pill("##lp", ImVec2(px, toolbarY + S(2)), "Problems", g_ui.logFilter == 1, problems)) g_ui.logFilter = 1;
        }
        dl->AddRectFilled(ImVec2(lx, listTop), ImVec2(lx + lw, bottom), P.panel, S(6));
        dl->AddRect(ImVec2(lx, listTop), ImVec2(lx + lw, bottom), P.line, S(6), 1.0f);
        {
            ImVec2 o = BeginScroll("##log", ImVec2(lx + 1, listTop + 1), ImVec2(lw - 2, bottom - listTop - 2));
            ImDrawList* ldl = ImGui::GetWindowDrawList();
            const float timeX = o.x + S(16);
            const float textX = timeX + Measure(FMono, 12.5f, "00:00:00").x + S(16);
            const float textW = fmaxf(S(45), lw - (textX - o.x) - S(16));
            float ly = o.y + S(13);
            for (const LogLine& l : g_app.log)
            {
                if (g_ui.logFilter == 1 && l.level != LogLevel::Warn && l.level != LogLevel::Error) continue;
                const float h = fmaxf(S(24), WrapHeight(FBody, 13.5f, textW, l.text.c_str()) + S(8));
                if (InView(ly, ly + h))
                {
                    const ImU32 ink = l.level == LogLevel::Error ? P.danger :
                        l.level == LogLevel::Warn ? P.warn : l.level == LogLevel::Ok ? P.good : P.text;
                    Text(ldl, FMono, 12.5f, ImVec2(timeX, ly), P.dim, l.time.c_str());
                    TextWrap(ldl, FBody, 13.5f, ImVec2(textX, ly), textW, ink, l.text.c_str());
                }
                ly += h;
            }
            static size_t lastCount = 0;
            if (g_app.log.size() != lastCount && ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - S(24))
                ImGui::SetScrollY(fmaxf(0, ly - o.y + S(10) - ImGui::GetWindowHeight()));
            lastCount = g_app.log.size();
            EndScroll(ly - o.y + S(10));
        }
    }
}
