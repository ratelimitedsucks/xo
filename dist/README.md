# X-Lite Optimizer

A single-exe Windows optimizer that replicates the tweaks found inside the
**Windows X-Lite "Optimum 11 25H2 Pro v2"** ISO — applied to a normal, running
Windows 10/11 install. Built with Rust + egui; ~5 MB, no dependencies, no installer.

## Running it

`XLiteOptimizer.exe` — double-click. It asks for UAC elevation (required: most
tweaks write `HKLM` / configure services / delete scheduled tasks).

If you just want to look around without admin, run it with `--no-elevate` from a
terminal — detection still works, apply will fail.

## How to use

1. **Click a preset** — `X-Lite Look` (visual/desktop only), `Recommended`
   (safe + reversible), or `Full Parity` (everything short of destructive) —
   or tick tweaks individually.
2. Each row shows the current state (**applied / not applied / partial**),
   the risk tier, and an ⓘ icon — hover it for what the tweak changes,
   whether it's reversible, and whether a reboot is needed.
3. **"Create restore point"** in the `More` menu first if applying anything
   Aggressive or Destructive.
4. **Apply** → watch the log. **Revert** undoes whatever has a revert recipe
   (one-way tweaks are skipped).
5. Open **Desktop Preview** to see a mock Windows desktop that mirrors your
   selections (taskbar alignment, dark mode, search box, extensions, hidden
   files, X-Lite start menu, custom context menu…).

## Risk tiers

- **Recommended** (green) — reversible, low blast radius.
- **Aggressive** (amber) — X-Lite defaults that trade convenience for leanness
  (hibernation off, Prefetch off, kernel locked in RAM, network services manual…).
- **Destructive** (red) — one-way or security-relevant: AppX removal, Edge
  removal, Defender off, Windows Update off, UAC off, optical drivers off.

## Notes / honest limitations

- **Defender**: Windows Tamper Protection blocks registry-level disable on a
  live system. Turn it off manually in Defender settings first, or apply from
  Safe Mode; the app will surface access-denied errors otherwise.
- **Deleted tasks** are backed up as XML to
  `C:\ProgramData\XLiteOptimizer\Backups\Tasks` before removal.
- The visual "X-Lite look" applies the registry-level parts (dark mode,
  left taskbar, compact explorer, seconds clock, context-menu additions).
  X-Lite's deeper shell mods (StartAllBack, ExplorerBlurMica acrylic) are
  third-party programs and can't be installed by this tool — the Desktop
  Preview approximates them.
- Deleted AppX/services/tasks are recoverable via Store/winget reinstall,
  `sfc /scannow`, or the task-XML backups.

## Dev flags

`--no-elevate` (skip UAC relaunch), `--screenshot <png>` (render ~1s then
save a screenshot and exit — used for automated visual tests),
`--view-preview` or `--view preview`, `--preset xlite-look|recommended|parity|all|<id>`.

The exe is **unsigned** — SmartScreen will warn on first run
(More info → Run anyway). Sign it or build from source if distributing widely.

## Source

`C:\optimizer\xlite-optimizer` — `cargo build --release` (needs MSVC +
Windows SDK; run `build.cmd` which wraps vcvars64).
Analysis backing every tweak: `C:\optimizer\analysis\X-LITE-RECON.md`.
