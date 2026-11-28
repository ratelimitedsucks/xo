#include "theme.h"
#include "settings.h"

namespace xo
{
    Palette P;

    static constexpr ImU32 C(unsigned rgb, unsigned a = 255)
    {
        return ((ImU32)a << 24) | ((ImU32)(rgb & 0xFF) << 16) | ((ImU32)((rgb >> 8) & 0xFF) << 8) | (ImU32)((rgb >> 16) & 0xFF);
    }

    const ThemeDef kThemes[] = {
        { "Canvas", "Warm white with cobalt controls", true,
          C(0xF6F3EC), C(0xFFFDFA), C(0xFFFFFF), C(0xF4F5FF), C(0xFFFFFF), C(0xDDD8CE), C(0xC4BEB2),
          C(0x181C2A), C(0x424856), C(0x535B6A), C(0x616878), C(0x273CCD), C(0x885300), C(0xA52B49), C(0x137359) },
        { "Ember", "Graphite black with a signal orange", false,
          C(0x0D0C0C), C(0x110F0F), C(0x171514), C(0x1D1A19), C(0x201D1B), C(0x262220), C(0x332E2B),
          C(0xF5F1EE), C(0xD0C6BF), C(0xB4A9A0), C(0xA3978E), C(0xFF7A33), C(0xF5C04A), C(0xFF5A5F), C(0x5BD69B) },
        { "Glacier", "Blue-slate night with an ice accent", false,
          C(0x0A0D11), C(0x0D1116), C(0x12171E), C(0x171E27), C(0x1A212B), C(0x1E2631), C(0x29323F),
          C(0xEAF0F6), C(0xA1ACB9), C(0x6B7685), C(0x434D5A), C(0x5CC8FF), C(0xF5B640), C(0xFF6070), C(0x5BD69B) },
        { "Crimson", "Warm black with the X-Lite red", false,
          C(0x0E0C0D), C(0x120F10), C(0x181416), C(0x1E191B), C(0x211B1E), C(0x272023), C(0x33292D),
          C(0xF0ECED), C(0xB1A7AA), C(0x7A6F73), C(0x4E4548), C(0xF0394F), C(0xF5B640), C(0xFF6B5A), C(0x5BD69B) },
        { "Paper", "Light, warm paper with ink and orange", true,
          C(0xF1F0EC), C(0xE8E7E2), C(0xFFFFFF), C(0xF6F5F1), C(0xFFFFFF), C(0xDDDBD4), C(0xCBC8BF),
          C(0x16171A), C(0x4B4E55), C(0x6C6F76), C(0x787B83), C(0xE8590C), C(0xB87300), C(0xD1343B), C(0x1E9E64) },
        { "Monochrome", "Black surfaces with white controls and readable gray text", false,
          C(0x090909), C(0x101010), C(0x151515), C(0x212121), C(0x202020), C(0x303030), C(0x494949),
          C(0xFAFAFA), C(0xD6D6D6), C(0xBABABA), C(0xA4A4A4), C(0xF4F4F4), C(0xE2E2E2), C(0xFFFFFF), C(0xDEDEDE), true },
    };
    const int kThemeCount = (int)(sizeof(kThemes) / sizeof(kThemes[0]));

    const AccentDef kAccents[] = {
        { "Volt", C(0xC8F55A) }, { "Signal", C(0xFF7A33) }, { "Ice", C(0x5CC8FF) }, { "Crimson", C(0xF0394F) },
        { "Violet", C(0xA98BFF) }, { "Rose", C(0xFF6FAE) }, { "Mint", C(0x4FE3B5) }, { "Mono", C(0xE6E6E6) },
    };
    const int kAccentCount = (int)(sizeof(kAccents) / sizeof(kAccents[0]));

    static float Luma(ImU32 c)
    {
        return (0.2126f * (float)(c & 0xFF) + 0.7152f * (float)((c >> 8) & 0xFF) + 0.0722f * (float)((c >> 16) & 0xFF)) / 255.0f;
    }

    void ApplyTheme()
    {
        int t = g_set.theme;
        if (t < 0 || t >= kThemeCount) t = 0;
        const ThemeDef& d = kThemes[t];
        P.light = d.light;
        P.bg = d.bg; P.panel = d.panel; P.card = d.card; P.cardHi = d.cardHi; P.raised = d.raised;
        P.line = d.line; P.line2 = d.line2;
        P.text = d.text; P.dim = d.dim; P.mute = d.mute; P.faint = d.faint;
        P.accent = d.accent;
        if (!d.monochrome && g_set.accent >= 0 && g_set.accent < kAccentCount)
        {
            P.accent = kAccents[g_set.accent].col;
            // Near-white accents vanish on the light theme: use ink instead.
            if (d.light && Luma(P.accent) > 0.80f) P.accent = C(0x16171A);
        }
        P.warn = d.warn; P.danger = d.danger; P.good = d.good;
        P.onAccent = Luma(P.accent) > 0.55f ? C(0x0B0C0E) : C(0xFFFFFF);
        P.accentSoft = (P.accent & 0x00FFFFFF) | ((ImU32)(d.light ? 30 : 34) << 24);
        P.scrim = d.light ? C(0x16171A, 110) : C(0x000000, 150);
    }
}
