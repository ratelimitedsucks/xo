// XO — colour themes. The look: near-black carbon surfaces, hairline rules, one bright accent,
// Bahnschrift display type, square-cornered controls. Five presets + a free accent choice.
#pragma once
#include "imgui.h"

namespace xo
{
    struct Palette
    {
        bool  light = false;
        ImU32 bg = 0, panel = 0, card = 0, cardHi = 0, raised = 0;
        ImU32 line = 0, line2 = 0;
        ImU32 text = 0, dim = 0, mute = 0, faint = 0;
        ImU32 accent = 0, accentSoft = 0, onAccent = 0;
        ImU32 warn = 0, danger = 0, good = 0;
        ImU32 scrim = 0;
    };
    extern Palette P;

    struct ThemeDef
    {
        const char* name;
        const char* blurb;
        bool  light;
        ImU32 bg, panel, card, cardHi, raised, line, line2, text, dim, mute, faint, accent, warn, danger, good;
    };
    extern const ThemeDef kThemes[];
    extern const int kThemeCount;

    struct AccentDef { const char* name; ImU32 col; };
    extern const AccentDef kAccents[];
    extern const int kAccentCount;

    void ApplyTheme();          // from g_set.theme / g_set.accent
}
