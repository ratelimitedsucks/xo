# HANDOFF — XO (Windows optimizer)

**Current app: `C:\optimizer\xo`.** It replaces the Rust+egui "X-Lite Optimizer" in `C:\optimizer\xlite-optimizer`,
which is now legacy (its handoff is `HANDOFF-legacy-rust.md`). Start with `xo\README.md`.

## Updates (2026-11-27)

- XO now targets Windows 10 22H2 and Windows 11. The mini PC runs KernelOS Ten, build 19045,
  and is the target for sandbox tests and read-only checks. Leave live tweaks unapplied on both machines.
- The Debloat page stages individual app packages. The existing Apps category still has grouped
  switches. Individual options stay out of presets.
- The X-Lite look preset includes the legacy console palette from Optimum 11 V3. The separate ISO
  audit records the stock pointer, alternate cursor schemes, wallpaper and first-boot observations.
  The extracted cursor and wallpaper assets stay local.

## Owner decisions (2026-11-24)
- Name **XO**. C++ + Dear ImGui (D3D11, FreeType), like the Pulse app, but with **its own look**: Pulse was only
  the bar for "clean", not a template. XO is graphite black, has one bright accent (volt), Bahnschrift display type,
  square-cornered switches whose knob shows × off / ○ on, and tick-meter instruments.
- Tweaks = X-Lite image parity + curated, documented 25H2 extras. Risky tweaks stay, opt-in only.
- **This PC is Windows 10 19045, not a target: never apply tweaks here.** A future agent runs XO on a real 25H2
  machine (`xo\docs\AGENT-25H2-TESTPLAN.md`) and brings back real screenshots (`previews\<id>.png`).
- **No UAC prompts and no pop-up windows while unattended.** XO.exe is `asInvoker`; screenshots and UI tests
  render off-screen; the tests touch only sandbox keys under HKCU.

## State
| | |
|---|---|
| App | `xo\dist\XO.exe` (single file) + `xo\dist\xo-cli.exe` (console twin for scripts and agents) |
| Catalog | 157 tweaks: 108 from the X-Lite image (`xo\docs\CATALOG-AUDIT.md`), 49 documented extras (`xo\docs\EXTRAS-SOURCES.md`) |
| Tests | `xo\build\xo_tests.exe` (~1650 checks, sandbox + read-only), `XO.exe --uitest <dir>` (52-step end-to-end UI test), `XO.exe --shot <dir>` (all screens off-screen) |
| Screens | `xo\shots\*.png` (demo sandbox, 1280x820 @100%), `xo\shots\real\` (this PC read-only), `xo\shots\dpi150\` |
| Recon | `analysis\X-LITE-RECON.md`, `analysis\TWEAK-INVENTORY.md`, raw hive dumps in `analysis\`, ISO extract in `extracted\` |

## Architecture in one paragraph
`model.h` and `catalog_dsl.h` define tweaks as lists of actions (reg set/delete, service start/delete, task
enable/disable/delete, AppX removal, command, PowerShell) plus detection probes. `engine.cpp` executes and detects them
through native APIs (registry, SCM, Task Scheduler COM, WinRT PackageManager). It parses no command output, so it
works in every display language. Every change records its exact prior state in a journal (`journal.cpp`) for undo.
A sandbox mode maps everything into `HKCU\Software\XO-*`, which the tests, `--demo` and `xo-cli --sandbox` use.
`state.cpp` runs the engine on a worker thread. The views (`view_*.cpp`) are custom-drawn on the UI kit in `ui.cpp`.

## Added in the second night (2026-11-24)
- **Benchmark page** (`src/bench.*`, `src/view_bench.cpp`): Test before / Test after with auto-resume after a
  restart (HKCU RunOnce `XO.exe --bench-after`), a noise-aware diff, and a calibrated FPS stress test.
- **X-Lite look page** (`src/look.*`, `src/view_look.cpp`): one-click download, SHA-256 check, silent install and
  configuration of Everything, Open-Shell and ExplorerBlurMica, plus removal of what XO installed. Windhawk (translucent
  taskbar) is deferred: its unattended mod install exists only in a pre-release.
- Security fixes from an independent engine review: ProgramData\XO locked to admins, a journal and backup
  ownership check before elevated undo, undo can be retried, deletes refuse to run without a backup, and the
  fallback Explorer restart never runs elevated.

## Next steps
1. Run `xo\docs\AGENT-25H2-TESTPLAN.md` on a real 25H2 VM, including its benchmark and look sections. Fix whatever it finds, verify the medium-confidence
   items, and drop the real screenshots into `dist\previews\`.
2. Model gaps the catalog authors flagged: an edition gate (Pro vs Enterprise policies), `maxBuild` or "broken since
   KB", applying HKCU tweaks to the Default user profile too, AppX re-install for undo.
3. Optional: code-sign the exe (SmartScreen warns on unsigned downloads).
