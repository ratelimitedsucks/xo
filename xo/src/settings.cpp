#include "settings.h"
#include "util.h"
#include <cstdlib>
#include <string>
#include <vector>

namespace xo
{
    Settings g_set;
    bool g_noPersist = false;

    static std::wstring File() { return AppDataDir() + L"\\settings-redesign.ini"; }

    void LoadSettings()
    {
        if (g_noPersist) return;
        std::vector<uint8_t> bytes;
        if (!ReadFileBytes(File(), bytes)) return;
        std::string text(bytes.begin(), bytes.end());
        for (std::string line : Split(text, '\n'))
        {
            line = Trim(line);
            size_t eq = line.find('=');
            if (eq == std::string::npos || line[0] == '#') continue;
            std::string k = Trim(line.substr(0, eq)), v = Trim(line.substr(eq + 1));
            auto b = [&] { return v == "1" || v == "true"; };
            auto i = [&] { return atoi(v.c_str()); };
            if (k == "theme") g_set.theme = i();
            else if (k == "accent") g_set.accent = i();
            else if (k == "scale") { float s = (float)atof(v.c_str()); if (s >= 0.8f && s <= 1.5f) g_set.scale = s; }
            else if (k == "motion") g_set.motion = b();
            else if (k == "restore_point") g_set.restorePoint = b();
            else if (k == "auto_explorer") g_set.autoExplorer = b();
            else if (k == "show_paths") g_set.showPaths = b();
            else if (k == "compact") g_set.compact = b();
            else if (k == "win_w") g_set.winW = i();
            else if (k == "win_h") g_set.winH = i();
            else if (k == "maximized") g_set.maximized = b();
        }
    }

    void SaveSettings()
    {
        if (g_noPersist) return;
        std::string s = "# XO settings - delete this file to restore the defaults\n";
        s += Fmt("theme=%d\naccent=%d\nscale=%.2f\nmotion=%d\nrestore_point=%d\nauto_explorer=%d\nshow_paths=%d\ncompact=%d\nwin_w=%d\nwin_h=%d\nmaximized=%d\n",
                 g_set.theme, g_set.accent, g_set.scale, g_set.motion, g_set.restorePoint, g_set.autoExplorer, g_set.showPaths,
                 g_set.compact, g_set.winW, g_set.winH, g_set.maximized);
        WriteFileText(File(), s);
    }
}
