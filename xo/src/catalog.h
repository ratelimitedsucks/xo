// XO — catalog assembly, metadata and validation.
#pragma once
#include "model.h"
#include <string>
#include <vector>

namespace xo
{
    struct CategoryInfo
    {
        Category    cat;
        const char* label;      // "Privacy"
        const char* blurb;      // one line under the page title
    };
    const CategoryInfo& CatInfo(Category c);

    const char* TierLabel(Tier t);
    const char* SourceLabel(Source s);     // "X-Lite image"
    const char* SourceShort(Source s);     // "X-LITE"
    const char* StateLabel(State s);

    struct PresetInfo
    {
        const char* id;         // "essentials"
        const char* name;       // "Essentials"
        const char* blurb;
        uint32_t    bit;        // P_* bit, or 0 for X-Lite parity (computed from Source)
    };
    extern const PresetInfo kPresets[];
    extern const int kPresetCount;
    bool InPreset(const Tweak& t, const PresetInfo& p);
    const PresetInfo* FindPreset(const std::string& id);

    void add_xlite(std::vector<Tweak>& out);    // catalog_xlite.cpp
    void add_extras(std::vector<Tweak>& out);   // catalog_extras.cpp

    std::vector<Tweak> BuildCatalog();
    // Structural problems (empty = OK). Used by the tests and by --check.
    std::vector<std::string> ValidateCatalog(const std::vector<Tweak>& c);
}
