# XO on a real Windows 11 25H2 machine: test plan for an agent

XO was built and tested on a Windows 10 dev box. There, every system change ran in a sandbox registry
key and the real system was only *read*. This plan proves each tweak on a real, up-to-date
**Windows 11 Pro 25H2 (build 26200)** and captures real screenshots to fold back into the app.

Run it on a **disposable VM or test PC with a snapshot**, never on someone's daily machine.

## 0. Setup

1. Copy `dist\XO.exe` and `dist\xo-cli.exe` to e.g. `C:\XO\` on the test machine (or build with `build.bat`).
2. Take a VM snapshot ("clean").
3. Open an **elevated** terminal (the agent's own; XO itself never asks for elevation).
4. Baseline:
   ```
   C:\XO\xo-cli.exe --check --report C:\XO\out\check.json
   C:\XO\xo-cli.exe --scan  --report C:\XO\out\scan-before.json
   ```
   Record `os`, `build` and `ubr` from the report. On a clean 25H2 install most tweaks should read
   `not-applied`; `not-applicable` should only appear for tweaks with a higher `min_build`.

## 1. Per-tweak round trip (the core test)

For every id in `xo-cli --list` **except** the one-way and Destructive ones (do those in section 3):

```
xo-cli --apply <id> --no-restore-point --report out\<id>-apply.json
xo-cli --scan --report out\<id>-after.json          # state must be "applied" (or "not-present")
xo-cli --revert <id> --report out\<id>-revert.json  # state_after must be "not-applied"
```

A tweak **passes** when:
- apply exits 0, `results[0].result == "ok"` and `state_after == "applied"`;
- revert exits 0 and `state_after == "not-applied"`;
- nothing unexpected broke (Start opens, Settings opens, network works).

Group runs by category to save time. Restore the snapshot after every ~20 tweaks or after any failure.

### Undo journal check (once per category)

```
xo-cli --apply <all ids of the category, comma separated>
xo-cli --undo last
xo-cli --scan --report out\after-undo.json   # every tweak back to its before-state
```

## 2. Presets

On a fresh snapshot, apply each preset alone and rescan:
`essentials`, `privacy`, `performance`, `xlite-look`. After each one, sign out and back in, then check
that Start, Settings, Store, Windows Update (Settings > Windows Update > Check), Wi-Fi, printing
(Essentials must not touch it) and Explorer still work. **Essentials must break nothing.**

## 3. Risky and one-way tweaks (fresh snapshot each)

`xlite-full` with `--yes`, and individually: `defender-off`, `smartscreen`, `uac-off`, `firewall-off`,
`wu-off`, `appx-debloat`, `edge-remove`, `store-remove`, `compress-drive`, `del-xbox-svc`,
`del-legacy-svc`, `cpu-mitigations`, `download-warnings`. Record exactly what fails and the error text.

**Expected on a real 25H2 box (confirmed 2026-11-24):** some items are refused by Windows itself, not by XO.
XO now reports these as **"blocked by Windows"** (a separate tally from "failed"; CLI `result: "blocked"`,
and an apply whose only refusals are blocks still exits 0):
- `defender-off`: the Defender services (`WinDefend`, `WdFilter`, `WdBoot`, `WdNisDrv`, `WdNisSvc`,
  `SecurityHealthService`) are blocked by **Tamper Protection**; `Sense` usually goes through via the
  registry. Repeat with Tamper Protection turned off in Windows Security — most will still refuse on a
  running OS (X-Lite disabled them offline in the image).
- The `UsageAndQualityInsights-MaintenanceTask` (in "Turn off telemetry tasks") is a protected task →
  blocked. The other Application Experience tasks are simply "not present" on 25H2.
- `edge-remove`: Edge's uninstaller returns **code 93** outside the regions where Microsoft allows removal
  (Edge is a locked system component). XO now classifies 93 as **blocked**, not failed.

To actually turn Defender off on a running system, XO points the user to **Sordum Defender Control** (sordum.org)
with Tamper Protection off first — XO does not bundle or auto-run it. For app removals (`appx-debloat`, Xbox,
Store, media extensions) that fail because the app is running, add **`--force`** (GUI: the "Force" checkbox):
XO closes the package's own running instances, waits, then removes. Confirm on 25H2 that a running bundled
app (e.g. open the Xbox app, then `xo-cli --apply xbox-app-remove --force`) is closed and removed.

## 4. Items the catalog authors flagged as medium confidence

Verify each and report the observed behaviour:

| Tweak id | What to check |
|---|---|
| `click-to-do-off`, `lockscreen-widgets-off` | Policy documented as Insider-only: does Click to Do / lock-screen widgets actually go away on 26200? |
| `ai-models-deny` | `LetAppsAccessSystemAIModels=2`: inferred value; does Settings > Privacy > Generative AI show "Off / managed"? |
| `start-recommended-hide` | Pro honours HideRecommendedSection only with the redesigned Start: does the section disappear? |
| `web-search-off` | Bing results gone from Start search? |
| `start-promos-off`, `folder-discovery-off`, `explorer-home-hide` | Visible effect? |
| `office-feedback-off`, `office-*` | Only meaningful if Microsoft 365 is installed |
| `linkedin-app-remove` | Package name correct on 25H2 (`Get-AppxPackage *LinkedIn*`)? |
| Edge policies (`edge-*`) | Effect on a signed-in personal profile; note the "managed by your organization" banner |
| `webthreatdefusersvc`, `wcifs` (inside services tweaks) | Stock start types on 25H2: `sc qc` before applying anything |
| DoSvc changes | Can an elevated admin change it, or does it report access denied? |
| `ProgramDataUpdater`, `AitAgent`, `Location\Notifications` tasks | Do they exist on 25H2? If not, those actions show "not present" (fine) |
| `ShowRecommendations`, `TaskbarSn` values | What do they visibly do? |
| `compress-drive` | Does `compact /c /s /i /a /exe:XPRESS8K` exit 0 when some files are locked? If not, the tweak reads as failed even though it mostly worked |
| `edge-remove` | Does the Edge uninstaller run outside the EEA? |

## 5. Screenshots for the app (previews)

XO's tweak details show a real screenshot when `previews\<tweak-id>.png` sits next to `XO.exe`.
Visible tweaks to capture are those in categories `interface`, `explorer`, `context-menu`, plus
`recall-off`, `copilot-policy-off`, `start-recommended-hide` and `web-search-off`.

For each one:
1. Apply it and restart Explorer if needed (`xo-cli` broadcasts the change; for taskbar or Explorer tweaks also run
   `taskkill /f /im explorer.exe` and let Windows restart it).
2. Capture **only the region that changed** (taskbar strip, Start menu, an Explorer window, the right-click
   menu) as PNG at 100% scaling, ideally 600-900 px wide.
3. Save as `previews\<tweak-id>.png`. Optionally also save `previews\<tweak-id>-before.png`; the app currently
   shows only the after image, and the before image is reserved for a later before/after slider.
4. Revert the tweak before moving on.

Also capture the whole XO window on 25H2 (`XO.exe --shot out\shots` works anywhere and needs no elevation) and
a real run of the GUI apply flow, so the visuals can be compared with the Windows 10 renders in `shots\`.

## 6. Benchmarks (before/after proof)

1. On a fresh snapshot, sign in, wait 5 minutes, then run `xo-cli --bench before --report out\bench-before.json`
   (Standard, about 3 minutes).
2. Apply the `essentials` preset (or `xlite-full` on a separate snapshot), restart, sign in, and wait 5 minutes.
3. Run `xo-cli --bench after --report out\bench-diff.json`.
4. Repeat steps 1–3 once with **no** tweaks applied (restart only). That run shows the machine's noise floor:
   every metric in it should read "same".
5. In the GUI, check the auto-resume path once: Test before, apply, **Restart & test**. XO must reopen after
   sign-in by itself (HKCU RunOnce), run Test after and show the diff.

Report the diff tables. They are the honest numbers for what the tweaks do on 25H2.

## 7. X-Lite look (third-party tools)

On a fresh snapshot, from an elevated terminal:
```
xo-cli --look status
xo-cli --look install --report out\look-install.json
```
Then check by eye:
- File Explorer is frosted (acrylic, dark tint).
- The classic dark Start menu opens from the left-aligned taskbar's Start button and the Win key.
- Everything is installed but does not start at sign-in.

Take screenshots for `previews\`. Then run `xo-cli --look remove` and confirm everything is gone and Explorer works.
Verify the [T] items in `docs/LOOK-TOOLS.md` §6.6, especially:
- the ExplorerBlurMica 2.1.0 Explorer hang (#303), which decides 2.1.0 vs 2.0.1;
- whether the Everything installer shows a language prompt under `/S`;
- the Open-Shell skin options format (export it with `StartMenu.exe -backup`).

## 8. Report back

Return: the JSON reports from `out\`, a table of every tweak id with pass / fail / note, the answers to
section 4, and the `previews\` folder. Failures should quote the exact error text from the report.
