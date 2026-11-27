// XO — headless command line (for scripts and for an agent verifying tweaks on a real machine).
//
//   --list                         catalog as JSON
//   --check                        validate the catalog (exit 1 on problems)
//   --scan                         detect the state of every tweak
//   --apply <preset|id,id,...>     apply (preset ids: essentials, privacy, performance, xlite-look, xlite-full)
//   --revert <id,id,...>           revert to the Windows default
//   --undo <file.xoj|last>         undo a journal session
//   --dry-run                      show what would run, change nothing
//   --sandbox                      run against HKCU\Software\XO-Sandbox instead of the system (seeded on first use)
//   --no-restore-point             skip the restore point
//   --yes                          required for --apply/--revert of Destructive tweaks
//   --report <file.json>           also write the result as JSON
//
// Exit codes: 0 ok, 1 catalog problems, 2 some actions failed, 3 needs administrator, 4 bad arguments.
#pragma once
#include <string>
#include <vector>

namespace cli
{
    bool IsCliInvocation(const std::vector<std::wstring>& args);
    int  Run(const std::vector<std::wstring>& args, bool attachConsole);
}
