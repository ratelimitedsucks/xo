// XO — persisted UI preferences (%APPDATA%\XO\settings-redesign.ini).
#pragma once
#include <cstdint>

namespace xo
{
    struct Settings
    {
        int   theme = 5;            // Monochrome in the theme presets
        int   accent = -1;          // -1 = the theme's own accent, else index into kAccents
        float scale = 1.0f;         // UI scale on top of the monitor DPI
        bool  motion = true;        // animations
        bool  restorePoint = true;  // create a restore point before system-wide changes
        bool  autoExplorer = true;  // restart Explorer after interface changes
        bool  showPaths = true;     // show registry paths / exact changes in expanded rows
        bool  compact = false;      // denser rows
        // window placement (DIPs; 0 = default)
        int   winW = 0, winH = 0;
        bool  maximized = false;
    };
    extern Settings g_set;
    extern bool g_noPersist;        // screenshot / demo runs never read or write the file

    void LoadSettings();
    void SaveSettings();
}
