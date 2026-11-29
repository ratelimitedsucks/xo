#include "ui.h"
#include "settings.h"
#include "window.h"
#include <cmath>
#include <cstdio>
#include <unordered_map>

using xo::P;

namespace ui
{
    float scale = 1.0f;
    bool  instant = false;
    bool  recordMarks = false;

    namespace
    {
        struct AnimState { float v; int frame; };
        std::unordered_map<ImGuiID, AnimState> g_anim;
        int g_frame = 0;
        AppWindow* g_win = nullptr;
        float g_scrollTop = 0, g_scrollBottom = 0;
        std::unordered_map<std::string, ImRect> g_marks;
        inline float Sat(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
        ImVec4 F4(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }
    }

    void BeginFrame(AppWindow& w)
    {
        g_win = &w;
        scale = w.dpi * xo::g_set.scale;
        g_frame++;
        ImGuiStyle& st = ImGui::GetStyle();
        st.WindowPadding = ImVec2(0, 0);
        st.WindowBorderSize = 0; st.WindowRounding = 0; st.WindowMinSize = ImVec2(1, 1);
        st.ChildBorderSize = 0; st.ChildRounding = 0;
        st.PopupBorderSize = 1; st.PopupRounding = S(6);
        st.FramePadding = ImVec2(S(8), S(6)); st.FrameRounding = S(8); st.FrameBorderSize = 0;
        st.ItemSpacing = ImVec2(0, 0); st.ItemInnerSpacing = ImVec2(S(6), 0);
        st.ScrollbarSize = S(10); st.ScrollbarRounding = S(2); st.ScrollbarPadding = S(2);
        st.CircleTessellationMaxError = 0.18f;
        ImVec4* c = st.Colors;
        c[ImGuiCol_Text] = F4(P.text);
        c[ImGuiCol_TextDisabled] = F4(P.mute);
        c[ImGuiCol_WindowBg] = c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
        c[ImGuiCol_PopupBg] = F4(P.raised);
        c[ImGuiCol_Border] = F4(P.line2);
        c[ImGuiCol_FrameBg] = ImVec4(0, 0, 0, 0);
        c[ImGuiCol_FrameBgHovered] = c[ImGuiCol_FrameBgActive] = ImVec4(0, 0, 0, 0);
        c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
        c[ImGuiCol_ScrollbarGrab] = F4(A(P.text, 0.13f));
        c[ImGuiCol_ScrollbarGrabHovered] = F4(A(P.text, 0.24f));
        c[ImGuiCol_ScrollbarGrabActive] = F4(A(P.text, 0.34f));
        c[ImGuiCol_TextSelectedBg] = F4(A(P.accent, 0.35f));
        c[ImGuiCol_NavCursor] = F4(A(P.accent, 0.7f));
        c[ImGuiCol_ModalWindowDimBg] = ImVec4(0, 0, 0, 0);
        AnimCollect();
        g_marks.clear();
    }

    void Mark(const std::string& key)
    {
        if (!recordMarks) return;
        g_marks.try_emplace(key, ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()));
    }

    bool FindMark(const std::string& key, ImRect& out)
    {
        auto it = g_marks.find(key);
        if (it == g_marks.end()) return false;
        out = it->second;
        return true;
    }

    bool HasMark(const std::string& key) { return g_marks.count(key) != 0; }

    bool MotionEnabled()
    {
        static const bool windowsAllowsMotion = [] {
            BOOL enabled = TRUE;
            SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0);
            return enabled != FALSE;
        }();
        return !instant && xo::g_set.motion && windowsAllowsMotion;
    }

    float Dt()
    {
        float dt = ImGui::GetIO().DeltaTime;
        return dt > 1.0f / 30.0f ? 1.0f / 30.0f : dt;
    }

    // ------------------------------------------------------------------------------------------
    ImU32 A(ImU32 col, float m)
    {
        float a = (float)((col >> 24) & 0xFF) * m;
        ImU32 ia = (ImU32)(a < 0 ? 0 : (a > 255 ? 255 : a + 0.5f));
        return (col & 0x00FFFFFF) | (ia << 24);
    }

    ImU32 Mix(ImU32 a, ImU32 b, float t)
    {
        t = Sat(t);
        auto ch = [&](int sh) {
            float x = (float)((a >> sh) & 0xFF), y = (float)((b >> sh) & 0xFF);
            return (ImU32)(x + (y - x) * t + 0.5f) << sh;
        };
        return ch(0) | ch(8) | ch(16) | ch(24);
    }

    ImGuiID Id(const char* s, ImGuiID seed) { return ImHashStr(s, 0, seed); }

    float Anim(ImGuiID id, float target, float speed)
    {
        auto it = g_anim.try_emplace(id, AnimState{ target, g_frame }).first;
        AnimState& a = it->second;
        a.frame = g_frame;
        if (!MotionEnabled()) { a.v = target; return target; }
        float d = target - a.v;
        if (fabsf(d) < 0.002f) a.v = target;
        else
        {
            a.v += d * (1.0f - expf(-speed * Dt()));
            if (g_win) g_win->RequestFrames(2);
        }
        return a.v;
    }

    void AnimCollect()
    {
        if ((g_frame & 1023) != 0) return;
        for (auto it = g_anim.begin(); it != g_anim.end();)
            it = (g_frame - it->second.frame > 3000) ? g_anim.erase(it) : std::next(it);
    }

    // ------------------------------------------------------------------------------------------
    ImFont* Font(int f)
    {
        if (!g_win) return ImGui::GetFont();
        const Fonts& F = g_win->fonts;
        switch (f)
        {
        case FSemi: return F.semi;
        case FDisp: return F.display;
        case FDispSemi: return F.displaySemi;
        case FDispBold: return F.displayBold;
        case FMono: return F.mono;
        case FIcon: return F.icons ? F.icons : F.body;
        default: return F.body;
        }
    }

    static float TextPixels(float size) { return floorf((size < 16 ? fmaxf(14.0f, size + 1.75f) : size + 1.0f) * scale + .5f); }

    static float Track(float t) { return t == 0.0f ? 0.0f : t * scale; }

    ImVec2 Measure(int f, float size, const char* t, const char* end, float tracking)
    {
        ImFont* fn = Font(f);
        if (!end) end = t + strlen(t);
        ImVec2 sz = fn->CalcTextSizeA(TextPixels(size), FLT_MAX, 0.0f, t, end);
        if (tracking != 0.0f)
        {
            int n = 0;
            for (const char* s = t; s < end;) { unsigned int c; int len = ImTextCharFromUtf8(&c, s, end); if (len <= 0) break; s += len; n++; }
            if (n > 1) sz.x += Track(tracking) * (float)(n - 1);
        }
        return sz;
    }

    void Text(ImDrawList* dl, int f, float size, ImVec2 pos, ImU32 col, const char* t, const char* end, float tracking)
    {
        if (!t || (col >> 24) == 0) return;
        ImFont* fn = Font(f);
        const float px = TextPixels(size);
        if (!end) end = t + strlen(t);
        pos.x = floorf(pos.x + 0.5f); pos.y = floorf(pos.y + 0.5f);
        if (tracking == 0.0f) { dl->AddText(fn, px, pos, col, t, end); return; }
        const float tr = Track(tracking);
        float x = pos.x;
        for (const char* s = t; s < end;)
        {
            unsigned int ch; int len = ImTextCharFromUtf8(&ch, s, end);
            if (len <= 0) break;
            dl->AddText(fn, px, ImVec2(floorf(x + 0.5f), pos.y), col, s, s + len);
            x += fn->CalcTextSizeA(px, FLT_MAX, 0.0f, s, s + len).x + tr;
            s += len;
        }
    }

    float TextR(ImDrawList* dl, int f, float size, ImVec2 tr, ImU32 col, const char* t, float tracking)
    {
        float w = Measure(f, size, t, nullptr, tracking).x;
        Text(dl, f, size, ImVec2(tr.x - w, tr.y), col, t, nullptr, tracking);
        return tr.x - w;
    }

    void TextC(ImDrawList* dl, int f, float size, ImVec2 c, ImU32 col, const char* t, float tracking)
    {
        ImVec2 sz = Measure(f, size, t, nullptr, tracking);
        Text(dl, f, size, ImVec2(c.x - sz.x * 0.5f, c.y - sz.y * 0.5f), col, t, nullptr, tracking);
    }

    void TextClip(ImDrawList* dl, int f, float size, ImVec2 pos, float maxW, ImU32 col, const char* t)
    {
        if (maxW <= 0) return;
        ImFont* fn = Font(f);
        const float px = TextPixels(size);
        const char* end = t + strlen(t);
        if (fn->CalcTextSizeA(px, FLT_MAX, 0.0f, t, end).x <= maxW) { Text(dl, f, size, pos, col, t, end); return; }
        static const char ell[] = "\xE2\x80\xA6";
        float ew = fn->CalcTextSizeA(px, FLT_MAX, 0.0f, ell, ell + 3).x;
        const char* cut = t;
        fn->CalcTextSizeA(px, maxW - ew, 0.0f, t, end, &cut);
        while (cut > t && cut[-1] == ' ') cut--;
        float w = fn->CalcTextSizeA(px, FLT_MAX, 0.0f, t, cut).x;
        if (cut > t) Text(dl, f, size, pos, col, t, cut);
        Text(dl, f, size, ImVec2(floorf(pos.x + 0.5f) + w, pos.y), col, ell, ell + 3);
    }

    float WrapHeight(int f, float size, float width, const char* t)
    {
        if (!t || !*t) return 0;
        return Font(f)->CalcTextSizeA(TextPixels(size), FLT_MAX, width, t).y;
    }

    float TextWrap(ImDrawList* dl, int f, float size, ImVec2 pos, float width, ImU32 col, const char* t)
    {
        if (!t || !*t) return 0;
        pos.x = floorf(pos.x + 0.5f); pos.y = floorf(pos.y + 0.5f);
        dl->AddText(Font(f), TextPixels(size), pos, col, t, nullptr, width);
        return WrapHeight(f, size, width, t);
    }

    float CapsW(const char* t, float size) { return Measure(FDispSemi, size, t, nullptr, 1.1f).x; }

    float Caps(ImDrawList* dl, ImVec2 pos, ImU32 col, const char* t, float size)
    {
        Text(dl, FDispSemi, size, pos, col, t, nullptr, 1.1f);
        return CapsW(t, size);
    }

    void Icon(ImDrawList* dl, float size, ImVec2 c, ImU32 col, ImWchar glyph)
    {
        if (!g_win || !g_win->fonts.icons) return;
        ImFont* f = g_win->fonts.icons;
        const float px = floorf(size * scale + 0.5f);
        ImFontBaked* baked = f->GetFontBaked(px);
        const ImFontGlyph* g = baked ? baked->FindGlyphNoFallback(glyph) : nullptr;
        if (!g) return;
        const float k = px / baked->Size;
        ImVec2 p(c.x - (g->X0 + g->X1) * 0.5f * k, c.y - (g->Y0 + g->Y1) * 0.5f * k);
        f->RenderChar(dl, px, ImVec2(floorf(p.x + 0.5f), floorf(p.y + 0.5f)), col, glyph);
    }

    // ------------------------------------------------------------------------------------------
    void Hairline(ImDrawList* dl, float x0, float x1, float y, ImU32 col) { dl->AddRectFilled(ImVec2(floorf(x0), floorf(y)), ImVec2(floorf(x1), floorf(y) + 1), col); }
    void VLine(ImDrawList* dl, float x, float y0, float y1, ImU32 col) { dl->AddRectFilled(ImVec2(floorf(x), floorf(y0)), ImVec2(floorf(x) + 1, floorf(y1)), col); }

    void Logo(ImDrawList* dl, ImVec2 pos, float h, ImU32 xCol, ImU32 oCol)
    {
        // X: two heavy strokes in a square; O: a ring of the same weight. The mark reads "XO".
        const float t = h * 0.19f;
        const float x0 = pos.x, y0 = pos.y, x1 = pos.x + h, y1 = pos.y + h;
        const float inset = t * 0.42f;
        dl->AddLine(ImVec2(x0 + inset, y0 + inset), ImVec2(x1 - inset, y1 - inset), xCol, t);
        dl->AddLine(ImVec2(x1 - inset, y0 + inset), ImVec2(x0 + inset, y1 - inset), xCol, t);
        const float gap = h * 0.22f;
        const ImVec2 oc(x1 + gap + h * 0.5f, y0 + h * 0.5f);
        dl->AddCircle(oc, h * 0.5f - t * 0.5f, oCol, 40, t);
    }

    void TickMeter(ImDrawList* dl, ImVec2 a, ImVec2 b, float frac, int ticks, ImU32 on, ImU32 off, float partial, ImU32 partialCol)
    {
        const float w = b.x - a.x;
        const float gap = floorf(w / (float)ticks * 0.42f);
        const float tw = (w - gap * (float)(ticks - 1)) / (float)ticks;
        const int lit = (int)floorf(Sat(frac) * (float)ticks + 0.5f);
        const int litP = (int)floorf(Sat(frac + partial) * (float)ticks + 0.5f);
        for (int i = 0; i < ticks; i++)
        {
            const float x = a.x + (float)i * (tw + gap);
            ImU32 c = i < lit ? on : (i < litP ? partialCol : off);
            // every 5th tick is taller: the instrument look
            const float top = (i % 5 == 0) ? a.y : a.y + (b.y - a.y) * 0.22f;
            dl->AddRectFilled(ImVec2(floorf(x), floorf(top)), ImVec2(floorf(x + tw), floorf(b.y)), c, 1.0f);
        }
    }

    static void ProgressFill(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 color)
    {
        if (b.x <= a.x || b.y <= a.y) return;
        const int first = dl->VtxBuffer.Size;
        dl->AddRectFilled(a, b, color, (b.y - a.y) * .5f);
        ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl, first, dl->VtxBuffer.Size,
            a, ImVec2(b.x, a.y), Mix(color, P.panel, .18f), Mix(color, P.text, .28f));
    }

    void Bar(ImDrawList* dl, ImVec2 a, ImVec2 b, float frac, ImU32 col, ImU32 track)
    {
        if (b.x <= a.x || b.y <= a.y) return;
        const float h = b.y - a.y;
        dl->AddRectFilled(a, b, track, h * .5f);
        const float end = a.x + (b.x - a.x) * Sat(frac);
        ProgressFill(dl, a, ImVec2(end, b.y), col);
        if (MotionEnabled() && frac > 0.02f && frac < .98f && end - a.x > S(28))
        {
            const float t = (float)fmod(ImGui::GetTime() * .75, 1.0);
            const float x = a.x + (end - a.x) * t;
            dl->PushClipRect(a, ImVec2(end, b.y), true);
            dl->AddRectFilledMultiColor(ImVec2(x - S(28), a.y), ImVec2(x, b.y), A(P.text, 0), A(P.text, .24f), A(P.text, .24f), A(P.text, 0));
            dl->AddRectFilledMultiColor(ImVec2(x, a.y), ImVec2(x + S(22), b.y), A(P.text, .24f), A(P.text, 0), A(P.text, 0), A(P.text, .24f));
            dl->PopClipRect();
            if (g_win) g_win->RequestFrames(1);
        }
    }

    void Indeterminate(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, ImU32 track)
    {
        if (b.x <= a.x || b.y <= a.y) return;
        dl->AddRectFilled(a, b, track, (b.y - a.y) * .5f);
        const bool animate = MotionEnabled();
        const float w = b.x - a.x, segment = w * .36f;
        const float t = animate ? (float)fmod(ImGui::GetTime() * .81, 1.0) : .5f;
        const float x = a.x + (w + segment) * t - segment;
        ProgressFill(dl, ImVec2(fmaxf(x, a.x), a.y), ImVec2(fminf(x + segment, b.x), b.y), col);
        if (animate && g_win) g_win->RequestFrames(2);
    }

    void Spinner(ImDrawList* dl, ImVec2 c, float r, ImU32 col)
    {
        const bool animate = MotionEnabled();
        const float t = animate ? (float)ImGui::GetTime() * 5.0f : 0.0f;
        dl->PathArcTo(c, r, t, t + 4.2f, 24);
        dl->PathStroke(col, S(2) < 1.5f ? 1.5f : S(2));
        if (animate && g_win) g_win->RequestFrames(2);
    }

    void CheckMark(ImDrawList* dl, ImVec2 c, float size, ImU32 col, float thick)
    {
        const float s = size * 0.5f;
        ImVec2 pts[3] = { ImVec2(c.x - s * 0.85f, c.y + s * 0.02f), ImVec2(c.x - s * 0.25f, c.y + s * 0.6f), ImVec2(c.x + s * 0.9f, c.y - s * 0.62f) };
        dl->AddPolyline(pts, 3, col, Sf(thick));
    }

    void CrossMark(ImDrawList* dl, ImVec2 c, float size, ImU32 col, float thick)
    {
        const float s = size * 0.5f;
        dl->AddLine(ImVec2(c.x - s, c.y - s), ImVec2(c.x + s, c.y + s), col, Sf(thick));
        dl->AddLine(ImVec2(c.x + s, c.y - s), ImVec2(c.x - s, c.y + s), col, Sf(thick));
    }

    void Dot(ImDrawList* dl, ImVec2 c, float r, ImU32 col) { dl->AddCircleFilled(c, r, col, 16); }

    void Grid(ImDrawList* dl, ImVec2 a, ImVec2 b, float step, ImU32 col)
    {
        const float r = Sf(0.9f);
        for (float y = a.y + step * 0.5f; y < b.y; y += step)
            for (float x = a.x + step * 0.5f; x < b.x; x += step)
                dl->AddRectFilled(ImVec2(floorf(x), floorf(y)), ImVec2(floorf(x) + r + 0.5f, floorf(y) + r + 0.5f), col);
    }

    // ------------------------------------------------------------------------------------------
    bool Hit(const char* id, ImVec2 pos, ImVec2 size, bool* hovered, bool* held, bool enabled)
    {
        if (size.x < 1) size.x = 1;
        if (size.y < 1) size.y = 1;
        ImGui::SetCursorScreenPos(pos);
        if (!enabled) ImGui::BeginDisabled();
        bool pressed = ImGui::InvisibleButton(id, size);
        bool h = ImGui::IsItemHovered(enabled ? 0 : ImGuiHoveredFlags_AllowWhenDisabled);
        if (!enabled) ImGui::EndDisabled();
        if (hovered) *hovered = h;
        if (held) *held = enabled && ImGui::IsItemActive();
        if (h && enabled) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        return pressed && enabled;
    }

    ImVec2 SwitchSize() { return ImVec2(S(40), S(22)); }

    bool Switch(const char* id, ImVec2 pos, bool on, bool enabled, bool pending)
    {
        const ImVec2 sz = SwitchSize();
        bool hov = false;
        bool pressed = Hit(id, pos, sz, &hov, nullptr, enabled);
        const ImGuiID aid = ImGui::GetItemID();
        const float t = Anim(aid, on ? 1.0f : 0.0f, 22.0f);
        const float h = Anim(aid + 1, hov && enabled ? 1.0f : 0.0f, 18.0f);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float r = sz.y * .5f;
        const ImVec2 b(pos.x + sz.x, pos.y + sz.y);
        const float alpha = enabled ? 1.0f : .45f;
        const ImU32 offTrack = Mix(P.line2, P.mute, h * .35f);
        const ImU32 onTrack = Mix(P.accent, P.text, .18f * h);
        dl->AddRectFilled(pos, b, A(Mix(offTrack, onTrack, t), alpha), r);
        const ImVec2 knob(pos.x + r + (sz.x - sz.y) * t, pos.y + r);
        dl->AddCircleFilled(knob, r - S(3), A(Mix(P.text, P.onAccent, t), alpha), 24);
        if (pending)
            dl->AddRect(ImVec2(pos.x - S(2), pos.y - S(2)), ImVec2(b.x + S(2), b.y + S(2)), A(P.accent, .86f), r + S(2), 1.5f);
        return pressed;
    }

    float ButtonW(const char* label, ImWchar glyph)
    {
        return Measure(FSemi, 13.0f, label).x + S(28) + (glyph ? S(22) : 0);
    }

    bool Button(const char* id, ImVec2 pos, ImVec2 size, const char* label, int kind, bool enabled, ImWchar glyph)
    {
        bool hov = false, held = false;
        bool pressed = Hit(id, pos, size, &hov, &held, enabled);
        Mark(std::string("btn:") + id);
        const ImGuiID buttonId = ImGui::GetItemID();
        const float h = Anim(buttonId, hov && enabled ? 1.0f : 0.0f, 20.0f);
        const float push = MotionEnabled() ? Anim(Id("button-press", buttonId), held && enabled ? 1.0f : 0.0f, 30.0f) : 0.0f;
        pos.y += S(2) * push;
        size.y -= S(2) * push;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 b(pos.x + size.x, pos.y + size.y);
        const float r = S(9);
        ImU32 fg;
        if (!enabled)
        {
            dl->AddRect(pos, b, P.line2, r, 1.0f);
            fg = P.faint;
        }
        else if (kind == 1)
        {
            dl->AddRectFilled(pos, b, Mix(P.accent, P.light ? IM_COL32(0, 0, 0, 255) : IM_COL32(255, 255, 255, 255), 0.12f * h), r);
            fg = P.onAccent;
        }
        else if (kind == 2)
        {
            dl->AddRectFilled(pos, b, A(P.danger, 0.12f + 0.10f * h), r);
            dl->AddRect(pos, b, A(P.danger, 0.55f + 0.3f * h), r, 1.0f);
            fg = P.danger;
        }
        else if (kind == 3)
        {
            if (h > 0.01f) dl->AddRectFilled(pos, b, A(P.text, 0.06f * h), r);
            fg = Mix(P.dim, P.text, h);
        }
        else
        {
            dl->AddRectFilled(pos, b, A(P.text, 0.035f + 0.05f * h), r);
            dl->AddRect(pos, b, Mix(P.line2, P.mute, h * 0.8f), r, 1.0f);
            fg = P.text;
        }
        const float tw = Measure(FSemi, 13.0f, label).x + (glyph ? S(22) : 0);
        float x = floorf(pos.x + (size.x - tw) * 0.5f);
        const float cy = pos.y + size.y * 0.5f;
        if (glyph) { Icon(dl, 13.0f, ImVec2(x + S(7), cy), fg, glyph); x += S(22); }
        const ImVec2 ts = Measure(FSemi, 13.0f, label);
        Text(dl, FSemi, 13.0f, ImVec2(x, cy - ts.y * 0.5f - S(1)), fg, label);
        return pressed;
    }

    bool IconButton(const char* id, ImVec2 c, float size, ImWchar glyph, ImU32 col, float iconSize)
    {
        const float s = S(size);
        const ImVec2 pos(floorf(c.x - s * 0.5f), floorf(c.y - s * 0.5f));
        bool hov = false, held = false;
        bool pressed = Hit(id, pos, ImVec2(s, s), &hov, &held);
        const float h = Anim(ImGui::GetItemID(), hov ? 1.0f : 0.0f, 20.0f);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        if (h > 0.01f) dl->AddRectFilled(pos, ImVec2(pos.x + s, pos.y + s), A(P.text, (held ? 0.12f : 0.07f) * h), S(4));
        Icon(dl, iconSize, ImVec2(pos.x + s * 0.5f, pos.y + s * 0.5f), col ? col : Mix(P.mute, P.text, h), glyph);
        return pressed;
    }

    float PillW(const char* label) { return Measure(FSemi, 12.5f, label).x + S(24); }

    bool Pill(const char* id, ImVec2 pos, const char* label, bool on, int count)
    {
        char buf[96];
        if (count >= 0) snprintf(buf, sizeof(buf), "%s  %d", label, count);
        else snprintf(buf, sizeof(buf), "%s", label);
        const ImVec2 size(PillW(buf), S(28));
        bool hov = false;
        bool pressed = Hit(id, pos, size, &hov);
        Mark(std::string("btn:") + id);
        const ImGuiID aid = ImGui::GetItemID();
        const float t = Anim(aid, on ? 1.0f : 0.0f, 22.0f);
        const float h = Anim(aid + 1, hov ? 1.0f : 0.0f, 20.0f);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 b(pos.x + size.x, pos.y + size.y);
        dl->AddRectFilled(pos, b, Mix(A(P.text, 0.03f + 0.04f * h), P.accentSoft, t), S(4));
        dl->AddRect(pos, b, Mix(Mix(P.line, P.line2, h), A(P.accent, 0.7f), t), S(4), 1.0f);
        const ImVec2 ts = Measure(FSemi, 12.5f, buf);
        Text(dl, FSemi, 12.5f, ImVec2(pos.x + S(12), pos.y + (size.y - ts.y) * 0.5f - S(1)), Mix(Mix(P.dim, P.text, h), P.text, t), buf);
        return pressed;
    }

    bool Checkbox(const char* id, ImVec2 pos, bool* v, const char* label)
    {
        const float box = S(16);
        const ImVec2 ts = Measure(FBody, 13.0f, label);
        bool hov = false;
        bool pressed = Hit(id, pos, ImVec2(box + S(8) + ts.x, box > ts.y ? box : ts.y), &hov);
        Mark(std::string("chk:") + id);
        if (pressed) *v = !*v;
        const float t = Anim(ImGui::GetItemID(), *v ? 1.0f : 0.0f, 22.0f);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 b(pos.x + box, pos.y + box);
        dl->AddRectFilled(pos, b, Mix(A(P.text, hov ? 0.06f : 0.02f), P.accent, t), S(3));
        dl->AddRect(pos, b, Mix(hov ? P.mute : P.line2, P.accent, t), S(3), 1.0f);
        if (t > 0.05f) CheckMark(dl, ImVec2(pos.x + box * 0.5f, pos.y + box * 0.5f), box * 0.55f, A(P.onAccent, t), 1.8f);
        Text(dl, FBody, 13.0f, ImVec2(b.x + S(8), pos.y + (box - ts.y) * 0.5f - S(1)), hov ? P.text : P.dim, label);
        return pressed;
    }

    bool Segmented(const char* id, ImVec2 pos, float w, float h, int* v, const char* const* labels, int n, float rounding)
    {
        ImGui::PushID(id);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float pad = S(3);
        const float segW = (w - pad * 2) / (float)n;
        dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h), A(P.text, 0.035f), S(rounding));
        dl->AddRect(pos, ImVec2(pos.x + w, pos.y + h), P.line, S(rounding), 1.0f);
        const float ax = Anim(ImGui::GetID("##sel"), (float)*v, 24.0f);
        const ImVec2 pa(pos.x + pad + ax * segW, pos.y + pad), pb(pa.x + segW, pos.y + h - pad);
        dl->AddRectFilled(pa, pb, Mix(P.card, P.accent, .20f), S(8));
        bool changed = false;
        for (int i = 0; i < n; i++)
        {
            const ImVec2 sp(pos.x + pad + segW * (float)i, pos.y);
            bool hov = false;
            ImGui::PushID(i);
            if (Hit("##s", sp, ImVec2(segW, h), &hov) && *v != i) { *v = i; changed = true; }
            if (recordMarks) Mark(std::string("seg:") + id + ":" + std::to_string(i));
            ImGui::PopID();
            const float sel = 1.0f - fabsf(ax - (float)i);
            TextC(dl, FSemi, 12.5f, ImVec2(sp.x + segW * 0.5f, pos.y + h * 0.5f - S(1)), Mix(hov ? P.text : P.mute, P.text, sel), labels[i]);
        }
        ImGui::PopID();
        return changed;
    }

    bool SearchBox(const char* id, ImVec2 pos, float w, float h, char* buf, size_t n, const char* hint, bool focus)
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImGui::PushID(id);
        const ImGuiID fid = ImGui::GetID("##field");
        const bool active = ImGui::GetActiveID() == fid;
        const float f = Anim(fid + 7, active ? 1.0f : 0.0f, 20.0f);
        const ImVec2 b(pos.x + w, pos.y + h);
        dl->AddRectFilled(pos, b, Mix(A(P.text, 0.04f), A(P.text, 0.07f), f), S(4));
        dl->AddRect(pos, b, Mix(P.line, A(P.accent, 0.8f), f), S(4), 1.0f);
        Icon(dl, 12.0f, ImVec2(pos.x + S(16), pos.y + h * 0.5f), Mix(P.mute, P.text, f), GSearch);
        ImGui::SetCursorScreenPos(ImVec2(pos.x + S(30), pos.y + (h - S(13) * 1.33f) * 0.5f - S(2)));
        ImGui::PushFont(Font(FBody), TextPixels(13.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, S(2)));
        ImGui::SetNextItemWidth(w - S(30) - S(28));
        if (focus) ImGui::SetKeyboardFocusHere();
        bool changed = ImGui::InputTextWithHint("##field", "", buf, n);
        ImGui::PopStyleVar();
        ImGui::PopFont();
        if (!buf[0] && !active)
        {
            const ImVec2 ts = Measure(FBody, 13.0f, hint);
            Text(dl, FBody, 13.0f, ImVec2(pos.x + S(30), pos.y + (h - ts.y) * 0.5f - S(1)), P.mute, hint);
        }
        if (buf[0])
        {
            if (IconButton("##clear", ImVec2(b.x - S(14), pos.y + h * 0.5f), 20, GCancel, 0, 10.0f)) { buf[0] = 0; changed = true; }
        }
        ImGui::PopID();
        return changed;
    }

    float TagHeight() { return S(23); }

    float TagW(const char* label, ImWchar glyph)
    {
        return ceilf(Measure(FSemi, 11.5f, label).x) + S(16) + (glyph ? S(19) : 0);
    }

    float Tag(ImDrawList* dl, ImVec2 pos, const char* label, ImU32 col, bool filled, ImWchar glyph)
    {
        const float w = TagW(label, glyph), h = TagHeight();
        pos = ImVec2(roundf(pos.x), roundf(pos.y));
        const ImVec2 b(pos.x + w, pos.y + h);
        if (filled) dl->AddRectFilled(pos, b, A(col, .14f), S(6));
        dl->AddRect(pos, b, A(col, filled ? .30f : .55f), S(6));
        const float baseline = pos.y + h * .5f;
        const float iconWidth = glyph ? S(19) : 0;
        if (glyph) Icon(dl, 11.5f, ImVec2(pos.x + S(13), baseline), col, glyph);
        TextC(dl, FSemi, 11.5f, ImVec2(pos.x + (w + iconWidth) * .5f, baseline), col, label);
        return w;
    }

    bool Swatch(const char* id, ImVec2 c, float r, ImU32 col, bool selected)
    {
        const float hit = r + S(5);
        bool hov = false;
        bool pressed = Hit(id, ImVec2(c.x - hit, c.y - hit), ImVec2(hit * 2, hit * 2), &hov);
        const ImGuiID aid = ImGui::GetItemID();
        const float h = Anim(aid, hov ? 1.0f : 0.0f, 20.0f);
        const float s = Anim(aid + 1, selected ? 1.0f : 0.0f, 22.0f);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), col, S(4));
        if (s > 0.01f || h > 0.01f)
            dl->AddRect(ImVec2(c.x - r - S(4), c.y - r - S(4)), ImVec2(c.x + r + S(4), c.y + r + S(4)), A(P.text, 0.35f * h + 0.65f * s), S(6), Sf(1.5f));
        return pressed;
    }

    void Tooltip(const char* text, float wrap)
    {
        if (!ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort | ImGuiHoveredFlags_AllowWhenDisabled)) return;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(10), S(8)));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, S(5));
        ImGui::PushStyleColor(ImGuiCol_PopupBg, P.raised);
        ImGui::PushStyleColor(ImGuiCol_Border, P.line2);
        if (ImGui::BeginTooltip())
        {
            ImGui::PushFont(Font(FBody), TextPixels(12.5f));
            ImGui::PushTextWrapPos(S(wrap));
            ImGui::TextUnformatted(text);
            ImGui::PopTextWrapPos();
            ImGui::PopFont();
            ImGui::EndTooltip();
        }
        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar(2);
    }

    void NoDrag(ImVec2 a, ImVec2 b)
    {
        if (!g_win) return;
        RECT r{ (LONG)a.x, (LONG)a.y, (LONG)b.x, (LONG)b.y };
        g_win->noDrag.push_back(r);
    }

    // ------------------------------------------------------------------------------------------
    ImVec2 BeginScroll(const char* id, ImVec2 pos, ImVec2 size)
    {
        ImGui::SetCursorScreenPos(pos);
        ImGui::BeginChild(id, size, ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar);
        const ImVec2 wp = ImGui::GetWindowPos();
        g_scrollTop = wp.y;
        g_scrollBottom = wp.y + size.y;
        return ImVec2(wp.x, wp.y - ImGui::GetScrollY());
    }

    void EndScroll(float contentHeight)
    {
        ImGui::SetCursorPos(ImVec2(0, 0));
        ImGui::Dummy(ImVec2(1, contentHeight > 1 ? contentHeight : 1));
        ImGui::EndChild();
    }

    bool InView(float y0, float y1) { return y1 >= g_scrollTop && y0 <= g_scrollBottom; }
}
