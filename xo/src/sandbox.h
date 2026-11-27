// XO — sandbox seeding: builds a fake "stock Windows" baseline under HKCU\<key> so the catalog can be
// exercised end-to-end (tests, --demo) without touching the real system.
#pragma once
#include "engine.h"
#include <string>
#include <vector>

namespace xo
{
    // Puts every action of the tweak into its NOT-applied baseline (sandbox engines only).
    void SeedBaseline(Engine& e, const Tweak& t);
    // Seeds the whole catalog: everything at baseline, then a deterministic share applied / half-applied.
    void SeedSandbox(Engine& e, const std::vector<Tweak>& catalog, uint32_t seed, float appliedShare, float partialShare);
    // Commands (netsh, powercfg, PowerShell...) cannot run in a sandbox. To exercise everything around them,
    // write the registry state the tweak's detection expects after apply (apply=true) or its baseline (apply=false).
    // Only acts when the given direction actually contains a command.
    void SimulateCommandEffects(Engine& e, const Tweak& t, bool apply);
    // Deletes HKCU\<key> entirely.
    void WipeSandbox(const std::wstring& key);

    // Snapshot of every value under HKCU\<key> as "path|name|type|hex" lines (sorted). Used to prove undo is exact.
    std::vector<std::string> SnapshotSandbox(const std::wstring& key);
}
