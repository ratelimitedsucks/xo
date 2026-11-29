// XO — the UI kit: custom-drawn controls on top of Dear ImGui's draw lists + invisible buttons.
// Sizes are "design" pixels at 100%; S() converts to real pixels (monitor DPI x user scale).
#pragma once
#include "imgui.h"
#include "imgui_internal.h"
#include "theme.h"
#include <string>

class AppWindow;

namespace ui
{
    enum FontId { FBody, FSemi, FDisp, FDispSemi, FDispBold, FMono, FIcon };

    // Segoe Fluent Icons / Segoe MDL2 Assets code points
    enum Glyph : ImWchar
    {
        GSearch = 0xE721, GSettings = 0xE713, GInfo = 0xE946, GWarning = 0xE7BA, GRefresh = 0xE72C,
        GChevronDown = 0xE70D, GChevronUp = 0xE70E, GChevronRight = 0xE76C, GShield = 0xE83D, GUndo = 0xE7A7,
        GFolder = 0xE838, GCopy = 0xE8C8, GDelete = 0xE74D, GLock = 0xE72E, GCheck = 0xE73E, GCancel = 0xE711,
        GHome = 0xE80F, GToolkit = 0xE90F, GView = 0xE890, GHistory = 0xE81C, GMinimize = 0xE921,
        GMaximize = 0xE922, GRestore = 0xE923, GClose = 0xE8BB, GAdmin = 0xE7EF, GClear = 0xE894,
        GPower = 0xE7E8, GFilter = 0xE71C, GSpeed = 0xEC4A, GRestorePt = 0xE777, GPaint = 0xE790, GDownload = 0xE896,
    };

    extern float scale;
    extern bool  instant;           // snap animations (screenshots)
    void  BeginFrame(AppWindow& w);
    inline float S(float v) { return floorf(v * scale + 0.5f); }
    inline float S(int v) { return S((float)v); }
    inline float S(double v) { return S((float)v); }
    inline float Sf(float v) { return v * scale; }
    float Dt();
    bool MotionEnabled();

    // colour
    ImU32 A(ImU32 col, float alphaMul);
    ImU32 Mix(ImU32 a, ImU32 b, float t);

    // animation
    ImGuiID Id(const char* str, ImGuiID seed = 0);
    float Anim(ImGuiID id, float target, float speed = 16.0f);
    void  AnimCollect();

    // text
    ImFont* Font(int f);
    ImVec2 Measure(int f, float size, const char* t, const char* end = nullptr, float tracking = 0.0f);
    void   Text(ImDrawList* dl, int f, float size, ImVec2 pos, ImU32 col, const char* t, const char* end = nullptr, float tracking = 0.0f);
    float  TextR(ImDrawList* dl, int f, float size, ImVec2 topRight, ImU32 col, const char* t, float tracking = 0.0f);
    void   TextC(ImDrawList* dl, int f, float size, ImVec2 center, ImU32 col, const char* t, float tracking = 0.0f);
    void   TextClip(ImDrawList* dl, int f, float size, ImVec2 pos, float maxW, ImU32 col, const char* t);
    float  TextWrap(ImDrawList* dl, int f, float size, ImVec2 pos, float width, ImU32 col, const char* t);   // returns height
    float  WrapHeight(int f, float size, float width, const char* t);
    float  Caps(ImDrawList* dl, ImVec2 pos, ImU32 col, const char* t, float size = 11.0f);                  // returns width
    float  CapsW(const char* t, float size = 11.0f);
    void   Icon(ImDrawList* dl, float size, ImVec2 center, ImU32 col, ImWchar glyph);

    // shapes
    void  Hairline(ImDrawList* dl, float x0, float x1, float y, ImU32 col);
    void  VLine(ImDrawList* dl, float x, float y0, float y1, ImU32 col);
    void  Logo(ImDrawList* dl, ImVec2 pos, float h, ImU32 xCol, ImU32 oCol);       // the XO mark, h = cap height
    void  TickMeter(ImDrawList* dl, ImVec2 a, ImVec2 b, float frac, int ticks, ImU32 on, ImU32 off, float partial = 0.0f, ImU32 partialCol = 0);
    void  Bar(ImDrawList* dl, ImVec2 a, ImVec2 b, float frac, ImU32 col, ImU32 track);
    void  Indeterminate(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, ImU32 track);
    void  Spinner(ImDrawList* dl, ImVec2 c, float r, ImU32 col);
    void  CheckMark(ImDrawList* dl, ImVec2 c, float size, ImU32 col, float thick = 1.6f);
    void  CrossMark(ImDrawList* dl, ImVec2 c, float size, ImU32 col, float thick = 1.6f);
    void  Dot(ImDrawList* dl, ImVec2 c, float r, ImU32 col);
    void  Grid(ImDrawList* dl, ImVec2 a, ImVec2 b, float step, ImU32 col);          // dot grid texture

    // controls (absolute screen positions; return true when clicked / changed)
    bool   Hit(const char* id, ImVec2 pos, ImVec2 size, bool* hovered = nullptr, bool* held = nullptr, bool enabled = true);
    ImVec2 SwitchSize();
    bool   Switch(const char* id, ImVec2 pos, bool on, bool enabled, bool pending);
    float  ButtonW(const char* label, ImWchar glyph = 0);
    // kind: 0 outline, 1 primary (accent), 2 danger, 3 quiet (text only)
    bool   Button(const char* id, ImVec2 pos, ImVec2 size, const char* label, int kind = 0, bool enabled = true, ImWchar glyph = 0);
    bool   IconButton(const char* id, ImVec2 center, float size, ImWchar glyph, ImU32 col = 0, float iconSize = 14.0f);
    float  PillW(const char* label);
    bool   Pill(const char* id, ImVec2 pos, const char* label, bool on, int count = -1);
    bool   Checkbox(const char* id, ImVec2 pos, bool* v, const char* label);
    bool   Segmented(const char* id, ImVec2 pos, float w, float h, int* v, const char* const* labels, int n, float rounding = 4.0f);
    bool   SearchBox(const char* id, ImVec2 pos, float w, float h, char* buf, size_t n, const char* hint, bool focus = false);
    float  TagW(const char* label, ImWchar glyph = 0);
    float  TagHeight();
    float  Tag(ImDrawList* dl, ImVec2 pos, const char* label, ImU32 col, bool filled = false, ImWchar glyph = 0);
    bool   Swatch(const char* id, ImVec2 center, float r, ImU32 col, bool selected);
    void   Tooltip(const char* text, float wrap = 320.0f);
    void   NoDrag(ImVec2 a, ImVec2 b);                 // mark a title-bar rect as interactive

    // Automation marks: named rects of interactive controls from the last frame (UI test / screenshots)
    extern bool recordMarks;
    void   Mark(const std::string& key);               // records the last item's rect (first one per frame wins)
    bool   FindMark(const std::string& key, ImRect& out);
    bool   HasMark(const std::string& key);

    // scrolling content area: BeginScroll returns the top-left of the content (already scrolled)
    ImVec2 BeginScroll(const char* id, ImVec2 pos, ImVec2 size);
    void   EndScroll(float contentHeight);
    bool   InView(float y0, float y1);                 // inside the current scroll region's visible band
}
