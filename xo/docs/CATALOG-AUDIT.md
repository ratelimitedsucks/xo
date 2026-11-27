# X-Lite catalog audit (`src/catalog_xlite.cpp`)

## Optimum 11 V3 (22621.1992)

The local ISO contains four Windows 11 Pro x64 images. This cross-check used index 1, **Defender Off**.
The Admin and Default user hives, SOFTWARE hive, first-boot script and WIM file inventory were inspected
offline. The ISO matched the SHA-256 of the earlier extracted copy. The index 1 SYSTEM hive failed the
WIM resource checksum, so service changes below are attributed to the setup script. The existing catalog
audit further down was done against the separate 25H2 image.

| Observed in index 1 | How XO handles it |
|---|---|
| No Edge executable or standalone Widgets package in the file inventory. The SOFTWARE hive also sets the Widgets policy to disabled. | The existing opt-in Edge action uses the installed browser's uninstaller and verifies the executable is gone. The separate Widgets switch uses the Windows 11 policy. |
| Both profiles hide the taskbar Search, Task View, Cortana and Chat buttons and show clock seconds. Their Explorer settings show hidden items and file extensions, use compact rows and open to This PC. | Task View and Search remain shared. Chat is gated to Windows 11 21H2 and 22H2. Cortana gets its own Windows 10 setting. Windows 10 also gets a per-user News and interests switch. |
| The Admin profile sets dark mode, disables minimize and taskbar animations and sets the native taskbar alignment value to centered. StartAllBack supplies the customized Start menu and taskbar. | The existing dark mode and animation tweaks cover the native settings. Left alignment in XO is an optional Windows 11 approximation using the built-in taskbar. |
| SetupComplete disables SysMain, makes Delivery Optimization manual, compresses Windows and both Program Files trees using XPRESS8K and creates a page file. | SysMain and Delivery Optimization already have individual controls. CompactOS provides OS file compression. The page-file cap elsewhere in the catalog comes from the earlier reference, since this setup script sets no size. |

### Desktop and startup appearance

The active Admin theme, `dark6.theme`, uses the bundled wallpaper, dark app and system modes, and
the stock Windows Default pointer scheme. Dark Elegant and Dark Crystal are two alternate schemes
registered in the image. Their cursor files and wallpaper can be applied from local theme copies
created from the ISO. Those media files are kept outside Git.

Both profile hives have the same legacy console palette, font and opacity. XO's `xlite-console` toggle
sets those values for new Windows Console Host windows. The Admin Startup shortcut targets a bundled
Clear utility. The setup command prompt performs first-boot provisioning and is separate from the normal
desktop. XO uses its existing scoped controls for startup delay, visual effects, SysMain, delivery
optimization and storage compression.

Microsoft documents separate feed controls for [Windows 10 News and interests](https://learn.microsoft.com/en-us/windows/client-management/mdm/policy-csp-feeds) and [Windows 11 Widgets](https://learn.microsoft.com/en-us/windows/client-management/mdm/policy-csp-newsandinterests#allownewsandinterests).

## Optimum 11 25H2 Pro v2

Port of the 84-tweak Rust catalog (`xlite-optimizer/src/tweaks.rs`) to the C++ model, re-checked against the
X-Lite "Optimum 11 25H2 Pro v2" image. Result: **107 tweaks** (56 Recommended, 32 Aggressive, 19 Destructive;
9 one-way). Sources: 98 XLiteImage, 3 XLiteSetup, 3 XLiteToolkit, 2 Microsoft, 1 Community.

| Category | Rec | Agg | Dest | Total |
|---|---|---|---|---|
| Privacy | 16 | 2 | 0 | 18 |
| Tasks | 2 | 1 | 0 | 3 |
| Services | 3 | 8 | 2 | 13 |
| Security | 0 | 2 | 6 | 8 |
| Performance | 4 | 5 | 0 | 9 |
| System | 1 | 5 | 2 | 8 |
| Interface | 15 | 5 | 0 | 20 |
| Explorer | 8 | 1 | 0 | 9 |
| ContextMenu | 6 | 0 | 0 | 6 |
| Apps | 1 | 1 | 6 | 8 |
| Updates | 0 | 2 | 3 | 5 |

## 1. Method

Everything was re-verified read-only against the raw artifacts, not only the recon report:

- **Offline hives** (`extracted/idx1/hives/{SYSTEM,SOFTWARE,defprofile,adminprofile}`, `extracted/idx2/hives/SYSTEM`)
  read with python-registry. Key **last-write timestamps** separate the layers:
  - `2024-04-01` = untouched Microsoft 26100 base, `2025-08-27` = Microsoft LCU servicing (both **stock**);
  - `2025-11-09 01:11-01:21` = X-Lite's offline reg import (the deliberate tweaks; `01:21:20` is the main batch);
  - `2025-11-09 02:35-02:37` = setup/specialize; `02:38-03:15` and `2025-11-11` = the builder's live session.
  A value equal to the stock default in a key last written in 2024 is **not** an X-Lite change.
- **idx1 vs idx2 SYSTEM** diff confirms the Defender-Off delta is exactly 7 services and gives their stock start types.
- `taskcache.json` + `idx1-tasks.txt` + `idx1/idx2-files.txt` for tasks; `AppxAllUserStore\Deprovisioned` for AppX.
- Stock defaults not in the image were cross-checked on this Windows 10 PC (read-only) where Win10 = Win11.

## 2. Most important corrections

1. **`optical` dropped — it was a false finding.** `cdfs`/`udfs` have `Start=4` in a key last written 2024-04-01, and
   are `4` on stock Windows 10 too: disabled is the Microsoft default (fs_rec loads them on demand). The old tweak
   warned "ISOs won't mount" and its revert set them to 3 (non-stock).
2. **Many "X-Lite disabled" services are stock.** RemoteRegistry, RemoteAccess, NetTcpPortSharing, ws2ifsl, hvcrash,
   MsKeyboardFilter, UevAgentDriver, DialogBlockingService, cnghwassist are already disabled on stock 24H2/25H2;
   NlaSvc, WlanSvc and RasMan are already Manual. Old reverts (e.g. RemoteRegistry→3, NlaSvc/WlanSvc→2) would have
   pushed systems *away* from stock. Only RpcLocator and PeerDistSvc remain from `remote-hardening`/`misc-svc`.
3. **AppVClient and shpamsvc were not "auto→manual", they were "disabled→manual"** (stock is 4). Setting them to 3 is a
   regression, so they were removed (as were ssh-agent, tzautoupdate, UevAgentService, which the image also moved 4→3).
4. **SysMain is Automatic in both image hives**; only SetupComplete.cmd disables it → `sysmain` is `XLiteSetup`.
5. **Defender revert fixed:** stock `WinDefend` is 2 (Automatic), not 3. Values now come from the idx2 hive
   (WinDefend 2, WdBoot 0, WdFilter 0, WdNisDrv 3, WdNisSvc 3, Sense 3, SecurityHealthService 3).
6. **Defender-off no longer adds things the image does not do** (`DisableAntiSpyware`/`DisableAntiVirus`, which are
   also ignored by current Defender, and the 4 Defender task disables). It is now the exact 7-service delta.
7. **Task deletions → task disables.** The image deleted task XMLs; deletion has no revert in the model, so XO
   disables them (reversible, Recommended). Per recon §4.2 the MemoryDiagnostic×3, ExploitGuard MDM Refresh,
   SynchronizeTimeZone(Data), PI\Sqm-Tasks, SpaceAgent/SpaceManager and RemoteAssistanceTask were **kept** by
   X-Lite and are no longer touched. Non-existent names (`SpacePort\SqmAgent`, `Power Efficiency
   Diagnostics\UsageAndQualityInsights`, `Time Zone\SynchronizeTimeZoneData`, `Location\WindowsActionTask`) were fixed
   or dropped; the UAQI task is `UsageAndQualityInsights\UsageAndQualityInsights-MaintenanceTask`.
8. **Security-lowering changes the recon missed are now listed as Destructive:** CPU speculative-execution
   mitigations off (`FeatureSettingsOverride/Mask=3`), download zone info off + `.exe/.bat/.vbs` marked low-risk,
   updates paused until year 3000. Web Threat Defense services moved from "niche services" (Recommended) into
   `smartscreen` (Destructive) because they are Enhanced Phishing Protection.
9. **AppX list rebuilt from the image's `Deprovisioned` keys** (38 packages). Old list used Win10 names absent from
   25H2 (`MicrosoftTeams`, `549981C3F5F10`, `People`, `WindowsCommunicationsApps`, `WindowsMaps`, `ZuneVideo`,
   `Getstarted`, `XboxApp`, `XboxGameOverlay`, `Copilot`) and missed `MSTeams`, `BingSearch`, `WindowsTerminal`,
   `CrossDevice`, `Client.WebExperience` (Widgets), `XboxIdentityProvider` and four codec/compat packages.
10. **Context menus re-dumped:** the image also adds a **Control Panel** cascade and a **Command Prompt** cascade
    (desktop, folders, folder background, drives); Safe Mode has a 4th entry (Command Prompt) and clears
    `safebootalternateshell`. `ctx-cmd-ps` ("app-only") is replaced by the real `ctx-cmd`.

## 3. Dropped old tweaks

| Old id | Why |
|---|---|
| `optical` | Stock state (see §2.1). |
| `remote-hardening` | RemoteRegistry/RemoteAccess/NetTcpPortSharing are stock-disabled; RpcLocator moved to `misc-svc`. |
| `no-interactive-svc` | `NoInteractiveServices=1` is the Windows default. |
| `rdp-off` | `fDenyTSConnections=1` is the Windows client default. |
| `no-cad` | `DisableCAD=1` is the default for non-domain PCs (same as stock Win10 baseline). |
| `oem` | Branding (`Windows X-Lite [FBConan]`), not an optimization — same reasoning as the drive label. |
| `edge-prelaunch` | `Policies\Microsoft\MicrosoftEdge\Main` is the legacy EdgeHTML policy; no effect on 25H2. `AllowTabPreloading` was not in the image. |
| `consumer-tasks` | Its tasks were kept by X-Lite (RemoteAssistance, ExploitGuard, Time Zone), legacy/non-existent (FamilySafetyUpload, SettingSync, RetailDemo) or moved (`Location\Notifications` → `location`). |
| `taskbar-anim` | Merged into `visualfx` (it is one of the image's Performance Options checkboxes). |
| `explorer-policies` | Split into `shortcut-resolve`, `low-disk-warn`, `no-openwith-store`; `NoActiveDesktop=1` is stock and was dropped (old revert deleted a stock value). |
| `net-svc-demand` | Split: `svc-demand` (Winmgmt, DPS, OneSyncSvc, wcifs), `lanmanserver`, UsoSvc → `wu-off`; NlaSvc/WlanSvc/RasMan stock, AppVClient/shpamsvc regressions. |
| `ctx-cmd-ps` | Not in the image; replaced by `ctx-cmd` (the image's Command Prompt cascade). |

## 4. Fixed / relabelled (kept ids)

- **Reverts restored to stock:** `pagefile` (`?:\pagefile.sys`, not `c:\pagefile.sys 0 0`), `defender-off`, `fast-ui`
  (`MenuShowDelay` back to 400), `black-logon` (no longer deletes the stock `Winlogon\Background="0 0 0"`),
  `onedrive-startup`, `gamebar`, `inking`, `cdm`, `no-recommend`, `explorer-details` (old had no revert),
  `wsearch`/`diagtrack`/`mapsbroker`/`dosvc` (Automatic, DelayedAutoStart untouched).
- **Faithful to the image:** `cdm` now sets the 15 image values only (old added 9 extras and silently "fixed" the
  OEM flag; that is now the separate Community tweak `cdm-oem`). `inking` adds TIPC; `gamebar` drops
  `AutoGameModeEnabled` (not in image, Game Mode is beneficial) and adds `GamepadNexusChordEnabled`; `no-recommend`
  drops `Start_TrackDocs` (not in image); `smartscreen` drops `Explorer\SmartScreenEnabled="Off"` (not in image);
  `crashdump` adds `LogEvent=0`; `pagefile` adds `SwapfileControl=0`; `uac-off` no longer touches
  `TypeOfAdminApprovalMode` (value 1 = default behavior).
- **Split:** `fast-ui` (menu delay, Recommended) vs `fast-shutdown` (AutoEndTasks etc., Aggressive, data-loss warning);
  `taskbar-btns` (Task View) vs `taskbar-quiet` (badges/flashing, Admin profile only); `snap-off` (Snap layouts
  flyout) vs `snap-bar`; `wu-off` (NoAutoUpdate + UsoSvc) vs `wu-pin` (25H2 pin, `minBuild 26200` so it never
  upgrades a 24H2 box) vs `wu-pause` vs `update-svc` (toolkit) vs `mrt-off`; `appx-debloat` split into consumer apps,
  inbox tools, Xbox, media extensions.
- **Re-tiered:** `wsearch`, `spooler`, `bgapps`, `widgets-off`, `ink-off`, `snap-*`, `sysmain`, `prefetch`,
  `onedrive-startup` → Aggressive (they turn off features some people use); `ceip-tasks`/`maint-tasks` →
  Recommended (now reversible disables); Web Threat Defense → Destructive (inside `smartscreen`).
- **Mechanism changes:** `hibernation` runs `powercfg /hibernate off` (+`HiberbootEnabled=0`) and is detected with
  `probeHibernate`; `securityhealth` moves the Run value to `Run\AutorunsDisabled` exactly like the image and adds the
  image's "hide all Windows Security notifications" policy; `onedrive-startup` also removes `Run\OneDrive` (the
  image only had `OneDriveSetup`, which on a live PC is already gone after first sign-in, so the old tweak did
  nothing); `firewall-off` gets registry detection instead of parsing localized `netsh` output; `compress-drive`
  gets a real revert (`compact /u /exe`, verified against `compact /?`).
- **Sources:** `sysmain`, `compress-drive`, `setup-leftovers` = XLiteSetup; `firewall-off`, `spooler-toggle`,
  `update-svc` = XLiteToolkit; `taskbar-left` (StartAllBack does this in the image) and `compactos` (image does the
  whole drive) = Microsoft; `cdm-oem` = Community.
- **Toolkit switches (`F_TOOLKIT`):** Firewall, Spooler, UpdateSVC, Widgets, UAC (Xbox sign-in fix), Snap layouts,
  Snap bar, Ink Workspace. Acrylic/ExplorerBlurMica skipped (third-party DLL).

## 5. Added (missed by the recon and the old catalog)

From the 01:21 import batch and the Admin/default profiles: `wu-pause` (pause until 3000), `mrt-off`,
`auto-maintenance` (`MaintenanceDisabled=1`), `gaming-mmcss` (MMCSS Games/NetworkThrottlingIndex),
`cpu-mitigations`, `download-warnings`, `firewall-prompts` (`DisableNotifications=1` on all firewall profiles),
`svc-demand` (Winmgmt and OneSyncSvc were also set to Manual), `lanmanserver`, `ntfs-8dot3`
(`NtfsDisable8dot3NameCreation=1`), `input-preload`, `adid`, `lang-list`, `feedback-never`, `suggested-actions`,
`lock-toasts`, `startup-delay`, `dynamic-lighting`, `keyboard-repeat`, `prtscn-clipboard`, `ctx-controlpanel`,
`ctx-cmd`, `appx-tools`/`appx-xbox` (incl. the `ms-gamebar` protocol fix — the image's value is a malformed
PowerShell literal; XO writes `%SystemRoot%\System32\systray.exe`), `appx-extensions`, `setup-leftovers`,
`spooler-toggle`, `update-svc`, `cdm-oem` (Community).

## 6. Image changes intentionally not ported

- Not reproducible / third party: StartAllBack, Winaero Tweaker, Everything, ExplorerBlurMica, classic calc1.exe,
  `smartscreen.exe` deletion (WRP-protected), WebView2 removal (breaks Search/Widgets/apps), OEM.bmp logo.
- Not optimizations: OEM branding, volume label, Pacific time zone, console color scheme, `Extras + Info.lnk`.
- `wmic UserAccount set PasswordExpires=False`: WMIC is removed in 25H2 and local-account policy has no registry
  probe in the model (see §7).
- Stock or no effect on 25H2: `Winlogon\Background`, `DisableCAD`, `DisableBackButton`, `NoActiveDesktop*`,
  `HideSCAMeetNow` (Win10 only), `Psched\NonBestEffortLimit` written to HKCU (no effect), `Start_SearchFiles`,
  `Start_NotifyNewApps` (legacy), PcaSvc/camsvc/StateRepository/cbdhsvc → auto (stock in 25H2),
  TrustedInstaller/UCPD → auto (servicing transients).
- Questionable or regressions: `NoDriveTypeAutoRun=1` in HKCU (less restrictive than the default 0x91),
  `ReportBootOk="0"`, AppVClient/shpamsvc/ssh-agent/tzautoupdate/UevAgentService 4→3, defaultuser0/system.sav
  deletion (OEM recovery uses system.sav), power-setting `Attributes=2` unhide (stock values unknown),
  `SideBySide\Configuration` servicing flags, `Lsa\RunAsPPL=0` (origin unclear — could be the VM's LSA-protection
  evaluation), `Location\WindowsActionDialog` (kept by the image), Admin-only `Start\ShowFrequentList`.

## 7. Model gaps (`model.h` / `catalog_dsl.h`)

- **No `REG_BINARY`.** Needed for `StartupApproved\Run` (the image disables OneDrive and SecurityHealth autostart
  that way — `03…`/`04…`) and for `Control Panel\Desktop\UserPreferencesMask` (image: `9c 12 07 80 12 00 00 00`),
  which holds most Performance Options checkboxes. `visualfx` and `onedrive-startup` approximate without it.
- **No AppX re-provision or task-XML restore op**, so AppX removals are one-way and task deletions became disables.
- **No probe for local-account policy** (password expiry), so the SetupComplete `PasswordExpires=False` step is not ported.
- Checked against `engine.cpp` (read-only), no change needed: probes and `Cmd` arguments are expanded with
  `ExpandEnvironmentStringsW` (so probes use `%SystemRoot%`/`%SystemDrive%`/`%ProgramFiles(x86)%`), a missing
  task/service/package probes as Absent (tweaks with absent X-Lite tasks still read Applied/NotPresent),
  `probeAbsent` uses `GetFileAttributesW` (works for folders), and a `probeWof` on a missing file is ignored.
  Because a non-zero exit code fails the step, `setup-leftovers` uses `if exist` guards and `spooler-toggle`
  starts the spooler with `Start-Service` (no error when already running) instead of `net start`.

## 8. Verify on a real 25H2 machine

- `webthreatdefusersvc` stock start type (revert assumes 2/Automatic) and whether Web Threat Defense services accept
  changes from an admin; whether **DoSvc** accepts a start-type change from an admin (SetupComplete ran as SYSTEM).
- Whether `ProgramDataUpdater`, `AitAgent`, `Location\Notifications` exist on 25H2 (otherwise NotPresent).
- `ShowRecommendations` (HKCU) and `TaskbarSn`: real effect on the 25H2 Start menu/taskbar is undocumented.
- `GlobalUserDisabled` (background apps) is still honored on 25H2; `AllowTelemetry=0` maps to Required on Pro.
- `wcifs` stock start type (revert assumes 2); `xbgm`, `AJRouter`, `spectrum` present on stock 25H2.
- Edge uninstaller behavior outside the EEA; `compact /u /exe` revert duration and free-space needs; whether
  `compact /c /s /i /a` returns exit code 0 when some files are locked (the engine treats non-zero as failure).
- `wu-pause`: deleting the UX pause values resumes updates without visiting Settings.

## 9. Full tweak table

| id | name | category | tier | source | presets | flags | one-way |
|---|---|---|---|---|---|---|---|
| `telemetry` | Turn off telemetry | Privacy | Recommended | XLiteImage | Ess+Priv | revert-deletes | no |
| `ceip` | Turn off CEIP | Privacy | Recommended | XLiteImage | Ess+Priv | revert-deletes | no |
| `consumer` | Block suggested app installs | Privacy | Recommended | XLiteImage | Ess+Priv | revert-deletes | no |
| `tailored` | Turn off tailored experiences | Privacy | Recommended | XLiteImage | Ess+Priv | revert-deletes | no |
| `cdm` | Turn off Windows suggestions | Privacy | Recommended | XLiteImage | Ess+Priv | revert-deletes | no |
| `cdm-oem` | Block OEM preinstalled apps | Privacy | Recommended | Community | Ess+Priv | revert-deletes | no |
| `bgapps` | Turn off background apps | Privacy | Aggressive | XLiteImage | Priv+Perf | revert-deletes | no |
| `inking` | Turn off inking and typing data | Privacy | Recommended | XLiteImage | Ess+Priv | revert-deletes | no |
| `diagtrack` | Disable telemetry service | Privacy | Recommended | XLiteImage | Ess+Priv | - | no |
| `wer` | Turn off error reporting | Privacy | Recommended | XLiteImage | Ess+Priv | - | no |
| `location` | Turn off location | Privacy | Aggressive | XLiteImage | Priv | - | no |
| `adid` | Turn off advertising ID | Privacy | Recommended | XLiteImage | Ess+Priv | - | no |
| `lang-list` | Hide language list from sites | Privacy | Recommended | XLiteImage | Ess+Priv | revert-deletes | no |
| `feedback-never` | Never ask for feedback | Privacy | Recommended | XLiteImage | Ess+Priv | revert-deletes | no |
| `suggested-actions` | Turn off suggested actions | Privacy | Recommended | XLiteImage | Priv | revert-deletes | no |
| `lock-toasts` | Hide notifications on lock screen | Privacy | Recommended | XLiteImage | Ess+Priv | revert-deletes | no |
| `trackprogs` | Stop tracking app launches | Privacy | Recommended | XLiteImage | Ess+Priv | explorer revert-deletes | no |
| `no-scoobe` | Stop setup reminders | Privacy | Recommended | XLiteImage | Ess+Priv | revert-deletes | no |
| `ceip-tasks` | Turn off telemetry tasks | Tasks | Recommended | XLiteImage | Ess+Priv | - | no |
| `maint-tasks` | Turn off WinSAT benchmark | Tasks | Recommended | XLiteImage | Perf | - | no |
| `auto-maintenance` | Turn off automatic maintenance | Tasks | Aggressive | XLiteImage | Perf | revert-deletes | no |
| `wsearch` | Disable Windows Search indexer | Services | Aggressive | XLiteImage | Perf | - | no |
| `sysmain` | Disable SysMain | Services | Aggressive | XLiteSetup | Perf | - | no |
| `dosvc` | Make Delivery Optimization manual | Services | Recommended | XLiteImage | Priv+Perf | - | no |
| `mapsbroker` | Set Maps Manager to manual | Services | Recommended | XLiteImage | Perf | - | no |
| `spooler` | Set Print Spooler to manual | Services | Aggressive | XLiteImage | Perf | - | no |
| `misc-svc` | Turn off niche services | Services | Recommended | XLiteImage | Perf | reboot | no |
| `fontcache` | Disable Font Cache service | Services | Aggressive | XLiteImage | Perf | - | no |
| `bitlocker-svc` | Disable BitLocker service | Services | Aggressive | XLiteImage | - | - | no |
| `svc-demand` | Set background services to manual | Services | Aggressive | XLiteImage | Perf | reboot | no |
| `lanmanserver` | Set file sharing to manual | Services | Aggressive | XLiteImage | Perf | reboot | no |
| `del-xbox-svc` | Delete Xbox game monitoring | Services | Destructive | XLiteImage | - | reboot | **yes** |
| `del-legacy-svc` | Delete legacy services | Services | Destructive | XLiteImage | - | reboot | **yes** |
| `spooler-toggle` | Turn off printing | Services | Aggressive | XLiteToolkit | - | toolkit | no |
| `smartscreen` | Turn off SmartScreen | Security | Destructive | XLiteImage | - | reboot | no |
| `defender-off` | Turn off Microsoft Defender | Security | Destructive | XLiteImage | - | reboot | no |
| `securityhealth` | Hide Windows Security alerts | Security | Aggressive | XLiteImage | - | - | no |
| `uac-off` | Turn off UAC | Security | Destructive | XLiteImage | - | toolkit reboot | no |
| `firewall-off` | Turn off Windows Firewall | Security | Destructive | XLiteToolkit | - | toolkit | no |
| `firewall-prompts` | Silence firewall block prompts | Security | Aggressive | XLiteImage | - | - | no |
| `cpu-mitigations` | Turn off Spectre/Meltdown fixes | Security | Destructive | XLiteImage | - | reboot revert-deletes | no |
| `download-warnings` | Turn off download warnings | Security | Destructive | XLiteImage | - | revert-deletes | no |
| `prefetch` | Turn off Prefetch | Performance | Aggressive | XLiteImage | Perf | reboot | no |
| `paging-exec` | Keep kernel in RAM | Performance | Aggressive | XLiteImage | Perf | reboot | no |
| `fast-ui` | Open menus instantly | Performance | Recommended | XLiteImage | Perf+Look | signout | no |
| `fast-shutdown` | Close hung apps faster | Performance | Aggressive | XLiteImage | Perf | signout revert-deletes | no |
| `visualfx` | Trim visual effects | Performance | Recommended | XLiteImage | Perf+Look | signout explorer | no |
| `startup-delay` | Remove startup app delay | Performance | Recommended | XLiteImage | Perf | revert-deletes | no |
| `power-throttle` | Turn off power throttling | Performance | Aggressive | XLiteImage | Perf | reboot revert-deletes | no |
| `gaming-mmcss` | Prioritize games | Performance | Aggressive | XLiteImage | Perf | reboot | no |
| `input-preload` | Don't preload the input panel | Performance | Recommended | XLiteImage | Perf | revert-deletes | no |
| `ntfs-8dot3` | Turn off 8.3 short names | System | Aggressive | XLiteImage | Perf | reboot | no |
| `hibernation` | Turn off hibernation | System | Aggressive | XLiteImage | Perf | - | no |
| `crashdump` | Turn off crash dumps | System | Aggressive | XLiteImage | - | reboot | no |
| `pagefile` | Cap the page file at 8 GB | System | Aggressive | XLiteImage | - | reboot | no |
| `compactos` | Compress Windows (CompactOS) | System | Aggressive | Microsoft | - | slow | no |
| `compress-drive` | Compress the whole C: drive | System | Destructive | XLiteSetup | - | slow | no |
| `setup-leftovers` | Delete setup leftovers | System | Destructive | XLiteSetup | - | - | **yes** |
| `linked-conn` | Show mapped drives to admin apps | System | Recommended | XLiteImage | - | reboot revert-deletes | no |
| `startup-sound` | Turn off startup sound | Interface | Recommended | XLiteImage | Look | revert-deletes | no |
| `dark-mode` | Use dark mode | Interface | Recommended | XLiteImage | Look | - | no |
| `taskbar-left` | Align taskbar to the left | Interface | Recommended | Microsoft | Look | explorer win11 revert-deletes | no |
| `clock-sec` | Show seconds in the clock | Interface | Recommended | XLiteImage | Look | explorer revert-deletes | no |
| `taskbar-btns` | Hide Task View button | Interface | Recommended | XLiteImage | Look | explorer revert-deletes | no |
| `taskbar-quiet` | Stop taskbar badges and flashing | Interface | Recommended | XLiteImage | Look | explorer revert-deletes | no |
| `searchbox` | Hide taskbar search box | Interface | Recommended | XLiteImage | Look | explorer revert-deletes | no |
| `snap-off` | Turn off Snap layouts flyout | Interface | Aggressive | XLiteImage | Look | toolkit win11 revert-deletes | no |
| `snap-bar` | Turn off Snap bar | Interface | Aggressive | XLiteImage | Look | toolkit win11 revert-deletes | no |
| `widgets-off` | Turn off Widgets | Interface | Aggressive | XLiteImage | Priv+Look | toolkit win11 revert-deletes | no |
| `ink-off` | Turn off Windows Ink Workspace | Interface | Aggressive | XLiteImage | - | toolkit revert-deletes | no |
| `gamebar` | Turn off Game Bar prompts | Interface | Recommended | XLiteImage | - | revert-deletes | no |
| `no-recommend` | Hide Start recommendations | Interface | Recommended | XLiteImage | Look | explorer win11 revert-deletes | no |
| `black-logon` | Turn off sign-in screen blur | Interface | Recommended | XLiteImage | Look | revert-deletes | no |
| `hide-settings` | Hide Maps and holographic pages | Interface | Recommended | XLiteImage | Look | revert-deletes | no |
| `jpeg-quality` | Keep wallpaper at full quality | Interface | Recommended | XLiteImage | Look | revert-deletes | no |
| `prtscn-clipboard` | Restore classic Print Screen | Interface | Recommended | XLiteImage | Look | signout revert-deletes | no |
| `keyboard-repeat` | Shorten key repeat delay | Interface | Recommended | XLiteImage | Perf | signout | no |
| `dynamic-lighting` | Turn off Dynamic Lighting | Interface | Aggressive | XLiteImage | Perf | revert-deletes | no |
| `cpanel-icons` | Open Control Panel in icon view | Interface | Recommended | XLiteImage | Look | revert-deletes | no |
| `sync-notifs` | Hide sync provider ads | Explorer | Recommended | XLiteImage | Ess+Priv | explorer revert-deletes | no |
| `fileext` | Show file extensions | Explorer | Recommended | XLiteImage | Look | explorer | no |
| `hidden-files` | Show hidden files | Explorer | Recommended | XLiteImage | Look | explorer | no |
| `this-pc` | Open File Explorer to This PC | Explorer | Recommended | XLiteImage | Look | revert-deletes | no |
| `compact-mode` | Use compact File Explorer | Explorer | Recommended | XLiteImage | Look | explorer win11 revert-deletes | no |
| `explorer-details` | Show extra Explorer details | Explorer | Recommended | XLiteImage | Look | explorer revert-deletes | no |
| `shortcut-resolve` | Don't search for shortcut targets | Explorer | Recommended | XLiteImage | Perf | revert-deletes | no |
| `low-disk-warn` | Hide low disk space warnings | Explorer | Aggressive | XLiteImage | - | revert-deletes | no |
| `no-openwith-store` | Stop Store lookups in Open with | Explorer | Recommended | XLiteImage | Look | revert-deletes | no |
| `ctx-kill` | Add Kill Unresponsive Tasks | ContextMenu | Recommended | XLiteImage | Look | - | no |
| `ctx-rexplorer` | Add Restart Explorer menu | ContextMenu | Recommended | XLiteImage | Look | - | no |
| `ctx-safemode` | Add Safe Mode menu | ContextMenu | Recommended | XLiteImage | Look | - | no |
| `ctx-sysprops` | Add System Properties item | ContextMenu | Recommended | XLiteImage | Look | - | no |
| `ctx-controlpanel` | Add Control Panel menu | ContextMenu | Recommended | XLiteImage | Look | - | no |
| `ctx-cmd` | Add Command Prompt menu | ContextMenu | Recommended | XLiteImage | Look | - | no |
| `wmp-privacy` | Skip Media Player privacy prompt | Apps | Recommended | XLiteImage | - | revert-deletes | no |
| `onedrive-startup` | Stop OneDrive at sign-in | Apps | Aggressive | XLiteImage | Priv+Perf | - | no |
| `appx-debloat` | Remove bundled consumer apps | Apps | Destructive | XLiteImage | - | - | **yes** |
| `appx-tools` | Remove inbox tool apps | Apps | Destructive | XLiteImage | - | - | **yes** |
| `appx-xbox` | Remove Xbox apps | Apps | Destructive | XLiteImage | - | - | **yes** |
| `appx-extensions` | Remove extra media extensions | Apps | Destructive | XLiteImage | - | - | **yes** |
| `store-remove` | Remove Microsoft Store | Apps | Destructive | XLiteImage | - | - | **yes** |
| `edge-remove` | Remove Microsoft Edge | Apps | Destructive | XLiteImage | - | - | **yes** |
| `wu-off` | Turn off automatic updates | Updates | Destructive | XLiteImage | - | - | no |
| `wu-pin` | Stay on Windows 11 25H2 | Updates | Aggressive | XLiteImage | - | win11 revert-deletes | no |
| `wu-pause` | Pause updates until 3000 | Updates | Destructive | XLiteImage | - | revert-deletes | no |
| `mrt-off` | Block MSRT from Windows Update | Updates | Aggressive | XLiteImage | - | revert-deletes | no |
| `update-svc` | Turn off Windows Update service | Updates | Destructive | XLiteToolkit | - | toolkit | no |

Validation: `cl /c /std:c++20 /EHsc /W4 /utf-8` compiles `catalog_xlite.cpp` with no warnings; a scratch harness
checks unique kebab-case ids, non-empty apply, observability (cmd/ps tweaks carry `.detect`), probes only in detect,
`F_REVERT_DELETES` only on pure RegSet tweaks, no presets on Destructive, Essentials only on Recommended, every
one-way tweak Destructive, toolkit flags, text length/ASCII rules — 0 errors, 0 warnings.

## 9. Independent review fixes (2026-11-24, after the port)

A second, independent review of both catalogs (and of the engine) led to these changes:

- `compress-drive` now also probes `%SystemDrive%\Users\Default\NTUSER.DAT` (outside the CompactOS set), so it no
  longer reads Applied just because CompactOS is on. Its warning says that its revert also undoes CompactOS.
- `firewall-off`: the Security and Maintenance notification switch is per-user, so it is now written to HKCU (it was HKLM, which Windows ignores).
- `defender-off`: the warning now says it is usually refused on a running system even with Tamper Protection off
  (protected antimalware services). X-Lite did this offline.
- `inking`: explicit revert to the real defaults (1/0/1/1, TIPC deleted) instead of deleting the values.
- `edge-remove`: the script now reports the uninstaller's exit code (0 or 19 = ok) and fails if Edge is present but setup.exe is not.
- `wu-pause`: revert also clears Windows Update's cached pause state in `UpdatePolicy\Settings`.
- `cdm`: the two lock-screen Spotlight values moved to a new tweak, `lockscreen-spotlight`, which is in the Privacy preset only.
  Essentials no longer changes the lock screen picture.
- `lock-toasts`: removed from Essentials, because it also hides alarms and calls on the lock screen.
- `spooler`: no longer stops the service immediately and is no longer in Performance (printing must keep working).
- `dosvc`: removed from presets until a real 25H2 machine confirms admins may change it.
- `hibernation`: revert tolerates hardware without S4 (`powercfg /hibernate on || exit /b 0`).
- `onedrive-startup`: uses the image's `StartupApproved` binary value; the probe accepts Task Manager's timestamped form.
- Extras: `teams-app-remove` dropped (`appx-debloat` already removes `MSTeams`), and `language-list-off` dropped (same value as `lang-list`).
