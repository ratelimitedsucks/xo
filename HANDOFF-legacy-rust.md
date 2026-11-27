# HANDOFF — X-Lite Optimizer (for refining agent)

You're picking up a working, shipped Rust+egui Windows optimizer built by
reverse-engineering the Windows X-Lite "Optimum 11 25H2 Pro v2" ISO.
It compiles, tests pass (9/9), and a distributable exe is staged.
Your job: **refine** — code quality, visuals, UI polish, desktop preview fidelity.

## Deliverables (current state)

| Item | Path | State |
|---|---|---|
| Distributable exe | `C:\optimizer\dist\XLiteOptimizer.exe` | 5.0 MB, unsigned, `requireAdministrator` manifest embedded, crimson-X icon |
| User README | `C:\optimizer\dist\README.md` | current |
| Full ISO recon report | `C:\optimizer\analysis\X-LITE-RECON.md` | 53 KB — the authoritative spec |
| Tweak inventory | `C:\optimizer\analysis\TWEAK-INVENTORY.md` | source data for the catalog |
| Source | `C:\optimizer\xlite-optimizer` | builds clean, zero warnings |
| UI screenshots | `C:\optimizer\analysis\shot-final-*.png` | latest captures of both views |

## Build & test (Git Bash)

```bash
cd /c/optimizer/xlite-optimizer
cmd //c "build.cmd build"            # debug build
cmd //c "build.cmd test"             # tests (manifest NOT embedded in test profile — required, else Windows refuses to run the test exe)
cmd //c "build.cmd build --release"  # release (embeds app.rc: manifest + icon)
cmd //c "target\\release\\xlite-optimizer.exe --no-elevate"                       # run UI (direct ./ execution -> Permission denied, use cmd //c)
cmd //c "target\\release\\xlite-optimizer.exe --screenshot C:\\optimizer\\analysis\\shot.png --no-elevate --view preview --preset xlite-look"  # headless visual test
```

`build.cmd` wraps `vcvars64.bat` + cargo (rustup is per-user; don't call cargo
directly outside it unless `~/.cargo/bin` is on PATH). Release build ~70-90s.

## egui 0.37 API traps (NEW release — docs/crates lag, no theme crates exist)

- `eframe::App` trait method is **`fn ui(&mut self, ui: &mut egui::Ui, frame: &mut Frame)`** — NOT `update(ctx)`.
- Panels: `egui::Panel::left/right/top/bottom(id)` (unified type; `.default_size()/.exact_size()/.size_range()`), `CentralPanel::default()`. All take `&mut Ui`.
- `CornerRadius` (not `Rounding`); `Painter::rect(rect, corner_radius, fill, stroke, StrokeKind)` — 5 args.
- Screenshots: `ctx.request_screenshot(once FnMut(Arc<ColorImage>))`.
- egui default fonts **lack ⚡●ⓘ⚠▸✕** — every icon is drawn as vector shapes in `theme.rs` (`icon_*`/`x_logo`/`status_dot`/`warn_icon`/`info_icon`). Never put glyph chars in `RichText` — they'll render as tofu boxes.
- `Response::context_menu` needs click sense — tweak rows use `.interact(Sense::click())` on the Frame response (Frame::show response is hover-only).
- No third-party theme crates support 0.37 → the X-Lite dark+crimson look is hand-rolled in `theme.rs`.

## File map

| File | Role |
|---|---|
| `src/model.rs` | `Action` enum, `RegVal`, `Tweak` (`Vec<Action>` fields + `..Default::default()`), `State`, `Hive`, `Tier`, `Category` |
| `src/tweaks.rs` | ~750-line data catalog, 84 tweaks via `tw!` macro — THE spec derived from the ISO |
| `src/exec.rs` | engine: `run_action`, `probe_action`, `detect_state`, reg/service/task/AppX impls, UAC relaunch, restore point. All `Command`s go through `cmd()` which sets `CREATE_NO_WINDOW` |
| `src/app.rs` | `OptimizerApp`: sidebar filters, tweak rows (checkbox+tier badge+state chip+ⓘ tooltip+warning), presets, log panel, confirm dialog, worker thread via `Msg` channel |
| `src/theme.rs` | colors + `apply()` visuals + vector icon fns |
| `src/preview.rs` | `DesktopFlags` + `draw()` — mock Win11 desktop (wallpaper/taskbar/Start menu/Explorer/context menu) driven by selected∪applied tweaks |
| `src/main.rs` / `lib.rs` | CLI args, entry; lib crate so `tests/` can import |
| `build.rs` + `app.rc` + `app.manifest` | embeds resources only when `PROFILE=release` |
| `tests/catalog.rs` | 9 integration tests: catalog integrity, unique ids, action shapes, reg round-trip in sandbox keys, detect logic, service probe |

## Fixes already applied (from code-review pass)

Console-window flashes (`CREATE_NO_WINDOW` everywhere), schtasks `/XML`
UTF-16LE decode + **raw-byte task backups** (were corrupt), unreachable row
context menu (sense), `More` menu left-click (`menu_button`), `ApplyOne`
race/stuck-busy (now `apply_indices` gated on `busy`, doesn't clear selection),
UAC relaunch arg forwarding, restore-point false-success (`try/catch`+exit 1),
absent-service probe satisfied, stale-scan overwrite (epoch-tagged `Msg::Scan`),
wrap mode (`Extend`→`Wrap` — warnings were being clipped), `reg_delete_value`
no longer creates the key, `is_admin` via `whoami /groups` (survives Server
service stopped), Win11 `os_label` fixup (ProductName lies, check build≥22000),
destructive-apply confirmation dialog, arg-parsing holes + zero-match preset
warning.

## Remaining issues — your refinement backlog

Priorities ordered:

1. **Re-audit the catalog** — a fidelity audit of `tweaks.rs` vs
   `TWEAK-INVENTORY.md` was requested but the agent returned no usable output.
   Do it fresh. KNOWN inventory corrections from the recon agent (§4.2 of
   X-LITE-RECON.md): X-Lite did **NOT** actually delete `MemoryDiagnostic`×3,
   `ExploitGuard Refresh`, `SynchronizeTimeZone`, `PI\Sqm-Tasks`, or
   `SpaceAgent/SpaceManager` task files — if the catalog marks them
   `TaskDelete`, the "source: X-Lite image" claim is wrong (either drop or
   relabel). `OemPreInstalledAppsEnabled=1` was left ON — may warrant a new tweak.
2. **Detection performance** — startup scan serially spawns ~33 `powershell.exe`
   procs for `appx-debloat` probes (~10-30s). Collapse into ONE PS script
   emitting all present package names.
3. **`compress-drive` has no progress/cancel** — legitimately ~60min on HDD;
   add per-job progress ("3/12 applied") + Cancel (thread kill flag).
4. **`detect_cmd` locale dependence** — `compact.exe` / `netsh` string matches
   are English-only → permanent `NotApplied` on localized Windows. Prefer
   registry/file probes or exit codes.
5. **AppX probe ignores provisioned packages** — also query
   `Get-AppxProvisionedPackage -Online` so a provisioned-but-absent package
   doesn't read Applied.
6. **Deletion-only tweaks read "applied" on stock systems** — `RegDelValue`/
   `ServiceDelete`/`TaskDelete` probes are satisfied when the artifact never
   existed. Either accept as "desired state" semantics (document) or add a
   `NotPresent` display state.
7. **`reboot_needed` never clears** once set; `task_exists_schtasks` transient
   failure → false "applied"; stderr merged into detect output could
   false-positive on localized error text.
8. **Selection/visibility UX** — Apply counts hidden-by-filter selections
   silently; show "N selected · M visible". Log panel has no Clear button;
   5000 `ui.label`s laid out per frame (fine now, wrap in collapsing scroll
   or truncate display if it grows).
9. **Screenshot-mode robustness** — no timeout if the callback never fires
   (occluded window); detection still runs during shot mode (PS churn).
   For CI, build an `asInvoker`-manifest variant — the release manifest's
   `requireAdministrator` prompts UAC before `main()` regardless of flags.
10. **`Panel::show(ui,…)` deprecation** — works, but 0.37 canonical is
    `show_inside`; verify warnings and migrate.
11. **PhoenixOS parity gap** (feature spec is `C:\optimizer\extracted\idx1\phoenix\PhoenixOS\`):
    X-Lite's toolkit has dedicated ON/OFF toggles (Firewall, Spooler, Windows
    Update, Widgets, UAC, Snap Layouts, Ink Workspace) — our catalog has some
    as one-way/incomplete; consider a "Toolkit" view mirroring those toggles.

## Refinement directions the user asked for

- **Theme customization** — the X-Lite look (dark+crimson) is the shipped
  preset; the user wants future user-customizable themes. `theme.rs` constants
  + `apply()` are the seam — make a `Theme` struct/preset enum now.
- **Desktop preview fidelity** — `preview.rs` is a painter-only mock. Extend
  `DesktopFlags` for more tweaks (search box, widgets icon, explorer ribbon
  style, transparency/blur approximation, StartAllBack-style taskbar).
- **UI polish** — verify right-click context menu on rows, confirm dialog,
  `hide applied`, and the `More` menu all behave live (screenshots only prove
  rendering).

## Environment quirks

- **No admin in this shell** — elevated exe can't be launched directly
  (`./target/release/xlite-optimizer.exe` → Permission denied); `cmd //c`
  works because Windows prompts UAC. All detection probes are read-only so
  `--no-elevate` + `--screenshot` works unelevated.
- Exe is **unsigned** → SmartScreen warns. Don't sign unless the user provides
  a cert.
- Windows machine; Git Bash shell — `cmd //c "..."` for .cmd files, escape
  `\` paths, write `.ps1` files instead of `powershell -Command "$..."`
  (bash eats `$`).
- Host runs Windows **10** build 19045 — some probes report n/a honestly.
