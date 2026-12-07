# XO

A Windows optimizer for official **Windows 10 22H2** and **Windows 11** installations. The catalog combines
findings from **Windows X-Lite Optimum 11 25H2 Pro v2**, a cross-check of **Optimum 11 V3 (22621.1992),
Defender Off**, and additional privacy, AI and performance settings.
[The catalog audit](docs/CATALOG-AUDIT.md) records the sources and what was verified.

C++20 + Dear ImGui 1.93 on Direct3D 11, FreeType text, no installer, no runtime: `dist\XO.exe` (one file)
plus `dist\xo-cli.exe` for scripts.

![Home workspace](shots/01-overview.png)

[Desktop preview](shots/10-preview-after.png) shows the proposed desktop alongside the changes it illustrates.

## What it does

- **192 tweaks** in 12 categories. Each entry shows the registry values, services, tasks or packages it
  changes, current values where available, and how to undo it. Build-specific tweaks are skipped in the GUI
  and CLI. On Windows 10, the X-Lite look preset can hide News and interests and the Cortana button.
- **Switch-based staging**: flip switches, review, apply. Nothing changes until you confirm. Risky changes
  (Defender, SmartScreen, firewall, UAC, update blocking, deletions) need an explicit acknowledgement.
- **Exact undo**: every apply session writes a journal of the *previous* value of everything it touched.
  Undo in *Activity* puts back what this PC had, not an assumed default. A restore point is made first.
- **Debloat**. Select individual apps, then review and apply the selected removals. Microsoft Store
  package removals apply to all users and deprovision the app for new profiles. To remove the Edge
  browser, select **Remove Microsoft Edge**. XO tries Microsoft's uninstaller, then removes the browser
  and its app registration if Windows blocks it. WebView2 remains installed. Fallback recovery files
  are stored under %ProgramData%\XO. Reinstall removed apps separately. The grouped controls remain
  in Apps. The per-app workflow was inspired by
  [Oneclick](https://github.com/QuakedK/Oneclick).
- **Presets**: Essentials (safe for everyone), Privacy, Performance, X-Lite look, X-Lite parity.
  Performance adds **XO High Performance** to Control Panel > Power Options on supported PCs.
  Select the plan there when you want to use it.
- **Toolkit**: the two-way switches X-Lite ships as scripts (printing, firewall, updates, UAC, widgets, snap, ink).
- **Desktop preview**. Capture the display where XO is open or view the current wallpaper.
  Proposed changes show the selected wallpaper and a summary of staged appearance settings.
  The Start, Explorer and right-click views display screenshots from the X-Lite 22H2 VM.
  Display captures stay in memory and can include visible windows.
- **Benchmark: Test before / Test after.** A diagnostics snapshot covers idle CPU and spikes, driver time,
  context switches, disk and network traffic at idle, processes, services, threads, handles, enabled tasks,
  startup programs, RAM, commit, program start time, small-file writes, boot time, free space, hibernation file
  and page file. It also runs a frame-rate stress test. After you apply tweaks, **Restart & test** registers a
  one-time resume, restarts Windows, reopens XO after sign-in, waits for idle, measures again and shows the diff.
  Every metric keeps its noise (run-to-run and half-vs-half spread), and a change smaller than that is reported
  as "no measurable change".
- **FPS test**: a D3D11 scene (instanced cubes, per-pixel work, a game-like CPU update) rendered off-screen
  without vsync, with 1 ms timer resolution and three frames in flight, like a game. It calibrates to about 6 ms
  per frame on the GPU it runs on, and "Test after" reuses the "Test before" load, so the two are comparable.
  It reports average FPS, 1% and 0.1% lows, frame-time variation and stutters per minute.
  Windows software rendering uses a lighter scene. Frame-rate comparisons require the same scene and load.
- **X-Lite look, one click**. In **Appearance → Desktop tools**, Windows 11 defaults to StartAllBack
  for the inline All Programs menu, Mica Explorer header and classic right-click menus from the
  22H2 reference VM. XO installs the official trial or configures the existing installation.
  StartAllBack requires a license after its trial. Windows 10 uses Open-Shell for the classic Start menu.
  The built-in Look tweaks apply the dark theme, compact Explorer, desktop and folder menu entries,
  and the classic Command Prompt palette. Taskbar alignment stays as set in Windows.
  **Activity** restores journaled settings. **Remove what XO installed** removes XO-managed tools.
- **Fast, language-independent detection**: registry, Service Control Manager, Task Scheduler COM and WinRT
  PackageManager. No command output is parsed. A full scan takes well under a second.
- **Wallpaper and pointers**. In **Appearance → Wallpaper and pointers**, select the X-Lite wallpaper, Windows Default,
  Dark Elegant or Dark Crystal and click **Apply appearance**. You can change either setting independently.
  XO checks the local media in the `appearance` folder beside the executable. The wallpaper file is
  `img0.jpg`, and the two dark pointer sets use the original `DarkElegant` and `DarkCrystal` directories.
  XO keeps the applied media in your local profile. Activity can restore a prior static wallpaper and
  the prior pointer values. Use Windows Personalization to restore a slideshow or per-monitor setup.
- **Six themes** (Monochrome by default, Canvas, Ember, Glacier, Crimson, and Paper), eight accents, UI scale,
  density and motion settings. XO follows the Windows reduced-motion setting.

## Running it

- Double-click **dist\XO.exe**. The startup screen checks Windows System Restore. If a restore point
  exists, XO opens the workspace. If none exists, XO attempts to create one. Windows may ask for
  administrator approval. You can open XO if approval is declined or System Restore is unavailable.
  XO uses the existing Windows System Protection configuration.
- To apply system-wide tweaks, choose **Restart as administrator**. Staged changes come along.
- **Settings → Restore points** controls the startup check and the pre-apply restore point.
- `XO.exe --demo` runs a sandboxed demo of Windows 11 25H2 under `HKCU\Software\XO-Demo`. Every button
  works, and nothing on the system changes.

## Command line (`xo-cli.exe`, same flags work on `XO.exe`)

```
xo-cli --check                         validate the catalog
xo-cli --list  [--report cat.json]     catalog as JSON
xo-cli --scan  [--report scan.json]    state of every tweak (read-only)
xo-cli --apply essentials --dry-run    what would run
xo-cli --apply telemetry,recall-off --report out.json     (elevated terminal)
xo-cli --apply debloat-clipchamp,debloat-solitaire --dry-run
xo-cli --revert telemetry
xo-cli --undo last
xo-cli --sandbox --apply xlite-full --yes                  (HKCU\Software\XO-Sandbox only)
xo-cli --bench before [--quick|--thorough] [--no-fps]      diagnostics snapshot
xo-cli --bench after --report diff.json                    snapshot + diff against before
xo-cli --bench fps | --bench diff
xo-cli --look status | install | remove [--only startallback,...]   X-Lite look tools (elevated)
```

Exit codes: 0 ok, 1 catalog problems, 2 some actions failed, 3 needs administrator, 4 bad arguments.

## Building and testing

Needs Visual Studio 2022/2026 with the C++ desktop workload (its bundled CMake and Ninja are used).

```
build.bat          -> dist\XO.exe, dist\xo-cli.exe, build\xo_tests.exe
build.bat test     -> also runs the tests
```

- `build\xo_tests.exe`: ~1650 checks. Catalog validation. Every tweak applied, detected, undone through the
  journal (byte-exact registry snapshot comparison) and reverted inside `HKCU\Software\XO-Test`. Read-only
  detection of the real system. Manifest check that XO.exe can never prompt for elevation.
- `XO.exe --uitest <dir>`: 77-step end-to-end UI test (now also Test before/after, the FPS test and the one-click look setup, all sandboxed). It drives the real interface with synthetic input in
  a window that is never shown: stage, review, apply, revert, undo, presets, filters, risk acknowledgement,
  themes, search. It runs against the sandboxed demo engine.
- `XO.exe --shot <dir> [--scene name] [--size WxH] [--scale 1.25] [--theme n]` renders every screen off-screen
  to PNG. Use `--scene startup` for a preview of the opening screen without a live restore-point operation.

Neither test touches the real system, and neither shows a window or a UAC prompt.

## Layout

| Path | What |
|---|---|
| `src/model.h`, `src/catalog_dsl.h` | Data model and the DSL the catalog is written in |
| `src/catalog_xlite.cpp`, `src/catalog_extras.cpp` | The tweaks |
| `src/engine.*`, `src/journal.*` | Apply / detect / undo against the system (or a sandbox key) |
| `src/state.*` | App state and the background worker |
| `src/ui.*`, `src/theme.*`, `src/window.*`, `src/gfx.*` | UI kit, themes, custom-chrome window, D3D11 |
| `src/view_*.cpp` | Screens |
| `src/cli.*` | Headless mode |
| `tests/test_main.cpp` | Tests |
| `docs/` | Catalog audit, extras sources, 25H2 test plan for an agent |
