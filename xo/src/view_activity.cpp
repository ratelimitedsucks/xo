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
        y += PageTitle(dl, ImVec2(x0, y), "ACTIVITY", "History & undo",
                       "Every apply session records the exact previous value of everything it touched. Undo puts this PC back the way it was, not to an assumed default.",
                       std::min(W, S(720))) + S(22);

        const float leftW = std::min(S(400), W * 0.42f);
        const float gap = S(16);
        const float bottom = b.y - S(28);

        // ---- sessions -------------------------------------------------------------------------------
        Caps(dl, ImVec2(x0, y), P.mute, "SESSIONS", 11.0f);
        if (IconButton("##openj", ImVec2(x0 + leftW - S(12), y + S(6)), 24, GFolder, 0, 12.0f)) OpenFolder(g_app.journalDir);
        Tooltip("Open the journal folder");
        const float listTop = y + S(24);
        dl->AddRectFilled(ImVec2(x0, listTop), ImVec2(x0 + leftW, bottom), P.card, S(6));
        dl->AddRect(ImVec2(x0, listTop), ImVec2(x0 + leftW, bottom), P.line, S(6), 1.0f);
        {
            ImVec2 o = BeginScroll("##sessions", ImVec2(x0 + 1, listTop + 1), ImVec2(leftW - 2, bottom - listTop - 2));
            ImDrawList* sdl = ImGui::GetWindowDrawList();
            float sy = o.y;
            if (g_app.sessions.empty())
            {
                TextWrap(sdl, FBody, 13.0f, ImVec2(o.x + S(18), sy + S(18)), leftW - S(36), P.mute,
                         "No changes made yet. When you apply tweaks, each session appears here with an Undo button.");
                sy += S(80);
            }
            for (size_t i = 0; i < g_app.sessions.size(); i++)
            {
                const JournalSession& s = g_app.sessions[i];
                ImGui::PushID((int)i);
                const float h = S(66);
                const float px = o.x + S(18);
                Text(sdl, FSemi, 13.5f, ImVec2(px, sy + S(13)), s.undone ? P.mute : P.text, s.title.empty() ? "Session" : s.title.c_str());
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
        Caps(dl, ImVec2(lx, y), P.mute, "LOG", 11.0f);
        {
            float rx = lx + lw;
            const float bw = ButtonW("Clear");
            rx -= bw;
            if (Button("##clear", ImVec2(rx, y - S(8)), ImVec2(bw, S(28)), "Clear", 3)) g_app.log.clear();
            const float cw = ButtonW("Copy");
            rx -= cw + S(4);
            if (Button("##copy", ImVec2(rx, y - S(8)), ImVec2(cw, S(28)), "Copy", 3))
            {
                std::string all;
                for (const LogLine& l : g_app.log) all += l.time + "  " + l.text + "\r\n";
                CopyToClipboard(all);
            }
            int problems = 0;
            for (const LogLine& l : g_app.log) problems += l.level == LogLevel::Warn || l.level == LogLevel::Error;
            float px = lx + CapsW("LOG", 11.0f) + S(18);
            if (Pill("##la", ImVec2(px, y - S(8)), "All", g_ui.logFilter == 0)) g_ui.logFilter = 0;
            px += PillW("All") + S(6);
            if (Pill("##lp", ImVec2(px, y - S(8)), "Problems", g_ui.logFilter == 1, problems)) g_ui.logFilter = 1;
        }
        dl->AddRectFilled(ImVec2(lx, listTop), ImVec2(lx + lw, bottom), P.panel, S(6));
        dl->AddRect(ImVec2(lx, listTop), ImVec2(lx + lw, bottom), P.line, S(6), 1.0f);
        {
            ImVec2 o = BeginScroll("##log", ImVec2(lx + 1, listTop + 1), ImVec2(lw - 2, bottom - listTop - 2));
            ImDrawList* ldl = ImGui::GetWindowDrawList();
            const float lh = S(19);
            float ly = o.y + S(10);
            int shown = 0;
            for (const LogLine& l : g_app.log)
            {
                if (g_ui.logFilter == 1 && l.level != LogLevel::Warn && l.level != LogLevel::Error) continue;
                if (InView(ly, ly + lh))
                {
                    ImU32 c = l.level == LogLevel::Error ? P.danger : l.level == LogLevel::Warn ? P.warn : l.level == LogLevel::Ok ? P.accent :
                              l.level == LogLevel::Step ? P.text : P.dim;
                    Text(ldl, FMono, 11.5f, ImVec2(o.x + S(14), ly), P.faint, l.time.c_str());
                    TextClip(ldl, FMono, 11.5f, ImVec2(o.x + S(84), ly), lw - S(100), c, l.text.c_str());
                }
                ly += lh;
                shown++;
            }
            static size_t lastCount = 0;
            if (g_app.log.size() != lastCount && ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - S(40)) ImGui::SetScrollHereY(1.0f);
            lastCount = g_app.log.size();
            EndScroll(ly - o.y + S(10));
        }
    }
}
