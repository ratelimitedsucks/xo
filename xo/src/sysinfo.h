// XO — what Windows this is.
#pragma once
#include <cstdint>
#include <string>

namespace xo
{
    struct SysInfo
    {
        uint32_t    build = 0;          // 26200
        uint32_t    ubr = 0;            // 7019
        std::string product;            // "Windows 11 Pro"
        std::string displayVersion;     // "25H2"
        std::string computer;
        bool        win11 = false;
        bool        elevated = false;
        bool        otherAccount = false;    // elevated with a different account than the signed-in user (HKCU is not theirs)
        std::string Label() const;      // "Windows 11 Pro 25H2 · 26200.7019"
    };
    const SysInfo& Sys();               // computed once
}
