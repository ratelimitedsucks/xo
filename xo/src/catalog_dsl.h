// XO — tiny DSL for writing the tweak catalog. Header-only.
//
//   void add_xlite(std::vector<xo::Tweak>& out)
//   {
//       using namespace xo; using namespace xo::dsl;
//       out.push_back({
//           .id = "telemetry", .name = "Turn off telemetry",
//           .summary = "Diagnostic data limited to the Security level",
//           .details = "Sets the AllowTelemetry policy to 0 ...",
//           .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::XLiteImage,
//           .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
//           .apply = { reg(LM, POL_DATACOLLECTION, "AllowTelemetry", 0) },
//       });
//   }
//
// Designated initializers must follow the field order of xo::Tweak (model.h).
#pragma once
#include "model.h"
#include <initializer_list>

namespace xo::dsl
{
    constexpr Hive LM = Hive::HKLM;
    constexpr Hive CU = Hive::HKCU;

    // Frequently used key paths
    constexpr const char* POL_WIN        = R"(SOFTWARE\Policies\Microsoft\Windows)";
    constexpr const char* POL_DATACOLLECTION = R"(SOFTWARE\Policies\Microsoft\Windows\DataCollection)";
    constexpr const char* POL_CLOUDCONTENT   = R"(SOFTWARE\Policies\Microsoft\Windows\CloudContent)";
    constexpr const char* POL_SYSTEM     = R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Policies\System)";
    constexpr const char* POL_EXPLORER   = R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Policies\Explorer)";
    constexpr const char* EXP_ADVANCED   = R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Advanced)";
    constexpr const char* CDM            = R"(SOFTWARE\Microsoft\Windows\CurrentVersion\ContentDeliveryManager)";
    constexpr const char* POL_EDGE       = R"(SOFTWARE\Policies\Microsoft\Edge)";
    constexpr const char* POL_WINDOWSAI  = R"(SOFTWARE\Policies\Microsoft\Windows\WindowsAI)";
    constexpr const char* POL_WU         = R"(SOFTWARE\Policies\Microsoft\Windows\WindowsUpdate)";
    constexpr const char* POL_WU_AU      = R"(SOFTWARE\Policies\Microsoft\Windows\WindowsUpdate\AU)";

    // ---- registry --------------------------------------------------------------------------
    inline Action reg(Hive h, const char* key, const char* name, uint32_t dword)
    {
        Action a; a.op = Op::RegSet; a.hive = h; a.key = key; a.name = name; a.type = RegType::Dword; a.num = dword; return a;
    }
    inline Action regQ(Hive h, const char* key, const char* name, uint64_t qword)
    {
        Action a; a.op = Op::RegSet; a.hive = h; a.key = key; a.name = name; a.type = RegType::Qword; a.num = qword; return a;
    }
    inline Action regSz(Hive h, const char* key, const char* name, const char* value)
    {
        Action a; a.op = Op::RegSet; a.hive = h; a.key = key; a.name = name; a.type = RegType::Sz; a.str = value; return a;
    }
    inline Action regExpand(Hive h, const char* key, const char* name, const char* value)
    {
        Action a; a.op = Op::RegSet; a.hive = h; a.key = key; a.name = name; a.type = RegType::ExpandSz; a.str = value; return a;
    }
    inline Action regMulti(Hive h, const char* key, const char* name, std::initializer_list<const char*> values)
    {
        Action a; a.op = Op::RegSet; a.hive = h; a.key = key; a.name = name; a.type = RegType::MultiSz;
        for (const char* v : values) { if (!a.str.empty()) a.str += '\n'; a.str += v; }
        return a;
    }
    // Binary value from a hex string, e.g. regBin(CU, key, "OneDrive", "030000000000000000000000")
    inline Action regBin(Hive h, const char* key, const char* name, const char* hex)
    {
        Action a; a.op = Op::RegSet; a.hive = h; a.key = key; a.name = name; a.type = RegType::Binary; a.str = hex; return a;
    }
    inline Action regDel(Hive h, const char* key, const char* name)
    {
        Action a; a.op = Op::RegDel; a.hive = h; a.key = key; a.name = name; return a;
    }
    inline Action regDelKey(Hive h, const char* key)
    {
        Action a; a.op = Op::RegDelKey; a.hive = h; a.key = key; return a;
    }

    // ---- services --------------------------------------------------------------------------
    inline Action svc(const char* name, uint32_t start, bool stopNow = false)
    {
        Action a; a.op = Op::SvcStart; a.key = name; a.num = start; a.stop = stopNow; return a;
    }
    inline Action svcDelete(const char* name)
    {
        Action a; a.op = Op::SvcDelete; a.key = name; return a;
    }

    // ---- scheduled tasks (path without leading backslash) ----------------------------------
    inline Action taskOn(const char* path)     { Action a; a.op = Op::TaskEnable;  a.key = path; return a; }
    inline Action taskOff(const char* path)    { Action a; a.op = Op::TaskDisable; a.key = path; return a; }
    inline Action taskDelete(const char* path) { Action a; a.op = Op::TaskDelete;  a.key = path; return a; }

    // ---- apps ------------------------------------------------------------------------------
    inline Action appx(const char* packageName) { Action a; a.op = Op::AppxRemove; a.key = packageName; return a; }

    // ---- commands (not observable: give the tweak a .detect list) --------------------------
    inline Action cmd(const char* program, const char* args, const char* desc, int blockCode = 0)
    {
        Action a; a.op = Op::Cmd; a.key = program; a.str = args; a.desc = desc; a.blockCode = blockCode; return a;
    }
    inline Action ps(const char* script, const char* desc, int blockCode = 0)
    {
        Action a; a.op = Op::PowerShell; a.str = script; a.desc = desc; a.blockCode = blockCode; return a;
    }

    // ---- probes (only inside .detect) ------------------------------------------------------
    inline Action probeWof(const char* path)        { Action a; a.op = Op::ProbeWof; a.key = path; return a; }
    inline Action probeAbsent(const char* path)     { Action a; a.op = Op::ProbeFileAbsent; a.key = path; return a; }
    inline Action probeHibernate(bool on)           { Action a; a.op = Op::ProbeHibernate; a.num = on ? 1 : 0; return a; }
}
