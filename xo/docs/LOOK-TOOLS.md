# XO "Set up the X-Lite look": third-party tools spec

## Current 22H2 appearance profile

The Windows 11 Desktop tools default uses the official StartAllBack 3.9.29 installer and a profile verified
against the running **Optimum 11 V3 (22621.1992)** Hyper-V reference. The guest includes StartAllBack 3.6.8,
which can render its blur and power flyout differently. The pinned installer hash and machine install
switch are published in the [Windows Package Manager manifest](https://github.com/microsoft/winget-pkgs/blob/master/manifests/s/StartIsBack/StartAllBack/3.9.29/StartIsBack.StartAllBack.installer.yaml).

- Start opens directly to inline All Programs with small icons, glyph shortcuts, and no account portrait.
- Explorer uses the Windows 11 command bar with a Mica header, classic context menus, and updated icons.
  The optional [Classic Explorer toolbar setup](#classic-explorer-toolbar) puts the command bar
  above the address bar on stock Windows 11 24H2 while keeping tabs.
- The built-in Look preset includes **Enable X-Lite window effects** on Windows 11. It copies the
  DWM override from Optimum 11 22H2, which restores rounded corners and acrylic in the stock QEMU
  comparison. Restart Windows after applying it or undoing it in History.
- A new install keeps the native taskbar. Existing StartAllBack installations keep their taskbar choice and
  ownership. Their profile changes are journaled like those for a new install.
- The built-in Look tweaks open Explorer to This PC in Compact view, add the X-Lite desktop and Explorer
  menu entries, and give classic Command Prompt its blue-on-dark palette.
- Open-Shell remains available for Windows 10. ExplorerBlurMica is a separate optional Windows 11 tool.
  Choose a StartAllBack setup or the Open-Shell and ExplorerBlurMica setup.

## Classic Explorer toolbar

On Windows 11 24H2 x64, select **Classic Explorer toolbar** under **Appearance → Desktop tools**.
XO downloads and verifies the official Windhawk 2.0 beta installer when needed, installs **Classic
Explorer navigation bar** 1.0.9 from Windhawk's catalog, selects **Classic navigation bar**, and
restarts Explorer. The beta is optional and starts unselected. XO preserves existing Windhawk
installations that lack the mod CLI and keeps the guide available for those users.

The corresponding CLI option is `xo-cli --look install --only explorer-toolbar`. **Remove what XO
installed** removes the toolbar mod installed by XO and leaves the Windhawk platform, which can
also manage other mods.

### Setup with stable Windhawk

1. Set up the X-Lite look in **Appearance → Desktop tools**. Keep **Win11 Command Bar** selected
   in StartAllBack's Explorer settings.
2. Install [stable Windhawk](https://github.com/ramensoftware/windhawk/releases/latest). In Windhawk,
   open **Explore** and install [Classic Explorer navigation bar](https://windhawk.net/mods/explorer-frame-classic)
   by m417z.
3. Under the mod's **Settings**, keep **Explorer style** set to **Classic navigation bar**. Restart
   Windows Explorer from Task Manager, then open a new Explorer window.

Windhawk 1.7.3 and the mod 1.0.9 were tested with StartAllBack 3.9.29 on Windows 11 24H2 x64
(26100.1742) in QEMU. To restore the stock toolbar order, disable the mod in Windhawk and restart
Explorer.

### Explorer toolbar Mica

On Windows 11 24H2 x64, select **Explorer toolbar Mica** under **Appearance → Desktop tools**.
The option exposes wallpaper-tinted Mica behind the command and address rows, puts the command bar
above the address bar, hides the Details button, and keeps tabs. It can set the order by itself.
The native address and search fields use compact outlines based on the stock QEMU comparison.
Folder breadcrumbs and navigation remain the controls provided by Windows 11 24H2.
For the full effect, use the native Windows 11 address bar. The Classic Explorer navigation bar
mod can leave its older address row gray.
The original X-Lite 22H2 guest uses StartAllBack's **Mica effect on top**. On stock 24H2, XO uses
[File Explorer Styler](https://windhawk.net/mods/windows-11-file-explorer-styler) 1.7.1 from Windhawk's
catalog. The [maintainer documents a regression in 1.7.2](https://github.com/ramensoftware/windhawk-mods/issues/7097)
that can skip windows using Classic Explorer navigation bar.

The corresponding CLI command is `xo-cli --look install --only explorer-mica`. The option starts
unselected and reuses Windhawk if its mod CLI is available. XO preserves an existing File Explorer
Styler installation and detects conflicts with ExplorerBlurMica and Windhawk's Taskbar Styler.
Use `xo-cli --look remove --only explorer-mica` to remove the profile installed by XO.

## Historical 25H2 tool research

This spec covers how XO downloads, installs, configures, detects and removes the free tools that recreate the desktop look of Windows X-Lite "Optimum 11 25H2" on a stock Windows 11 25H2 PC (build 26200). It is a spec only: nothing here was downloaded, run or installed on the dev box. It was researched on 2026-11-24 from the GitHub REST API, the vendors' own pages and source code, and the extracted image.

Companion docs: `analysis/X-LITE-RECON.md` §6 and §7.4 describe the image itself. The native, registry-only part of the look (`dark-mode`, `taskbar-left`, `clock-sec` and the rest of the `P_LOOK` preset in `src/catalog_xlite.cpp`) is already in the catalog and is not repeated here.

How sure each value is:
- **[V]**: verified by reading the API JSON, the vendor's source or docs, or the image files.
- **[C]**: taken from a reputable third party (Chocolatey, the vendor's forum) but not from first-party docs.
- **[T]**: has to be checked on the 25H2 test machine (`AGENT-25H2-TESTPLAN.md`).

---

## 0. What X-Lite actually ships (ground truth)

| Component | In the image | Evidence |
|---|---|---|
| StartAllBack 3.9.16 (paid, **not** reused) | Win7-style Start menu, left taskbar, blur on Start and taskbar | `ntuser-admin.json` → `Software\StartIsBack` (Admin profile only, `ntuser-default.json` has none) |
| ExplorerBlurMica **2.0.1.0** | `C:\ProgramData\PhoenixOS\Apps\Acrylic\` (DLL, `config.ini`, `register.cmd`, `uninstall.cmd`). **Not registered** in the image: `sw-microsoft.json` has no `{887D3A6A-…}` key, so the user has to run `register.cmd` by hand | DLL SHA-256 `F0FB61E3ABD19EEE67BA486045DA823A62F6B7E99FF4C51375BC280246FA49A5`, 427,008 bytes, unsigned **[V]** |
| Everything **1.4.1.895** (portable, renamed `Search.exe`) | `C:\ProgramData\PhoenixOS\Search\Search.exe`: no service, no autostart, no ini | SHA-256 `4E7F84FE…2C0AA5`, Authenticode valid, signer `CN=David Carpenter` **[V]** |
| Old Classic Calculator 2.0 (Winaero, Inno Setup 5.5.3) | `C:\Program Files\Calc\calc1.exe`, App Paths `calc.exe` → `calc1.exe` | `sw-microsoft.json` uninstall key `Old Classic Calculator for Windows 11 and Windows 10_is1` **[V]** |

### 0.1 StartAllBack settings X-Lite used, and their free equivalents

From `HKCU\Software\StartIsBack` (Admin profile) **[V]**:

| SAB value | Meaning | Free equivalent in XO |
|---|---|---|
| `TaskbarCenterIcons=2` | left-aligned taskbar | native `taskbar-left` (`TaskbarAl=0`) |
| `TaskbarLargerIcons=1`, `TaskbarSpacierIcons=-2`, `TaskbarOneSegment=0`, `FatTaskbar=0` | normal-size icons, compact spacing | stock Win11 is already close. Optional Windhawk `taskbar-icon-size` (not in the bundle) |
| `TaskbarBlur=1`, `TaskbarAlpha=101` (about 40 % opaque), `TaskbarTranslucentEffect=0` | blurred, translucent taskbar | stock dark taskbar with `EnableTransparency=1` (already 1 in the image), **or** optional Windhawk `windows-11-taskbar-styler` theme `TranslucentTaskbar` |
| `StartMenuBlur=1`, `StartMenuAlpha=101` | translucent Start menu | Open-Shell skin `Immersive` with the `DARK` and `TRANSPARENT_MORE` options |
| `FrameStyle=0`, `AlterStyle=""`, `TaskbarStyle=""`, `OrbBitmap=…\Orbs\` (the folder is empty) | default SAB visual style, default orb | Open-Shell `StartButtonType=AeroButton` (the round orb) |
| `HideUserFrame=1` | no user picture | Open-Shell skin option `USER_IMAGE=0` |
| `Start_MinMFU=9`, `Start_SortOverride=10`, `Start_NotifyNewApps=0`, `Start_AutoCascade=0`, `AllProgramsFlyout=0`, `Start_LargeAllAppsIcons=0` | 9 most-used programs, inline All Programs, no "new app" highlight | Open-Shell `RecentPrograms=Frequent`, `MaxRecentPrograms=9`, `CascadeAll=0` |
| `StartMetroAppsFolder=1` | Apps folder in All Programs | Open-Shell `AllProgramsMetro=1` (the default) |
| Right column: `Start_ShowUser`, `ShowMyDocs`, `ShowMyPics`, `ShowMyMusic`, `ShowDownloads`, `ShowMyComputer`, `ShowControlPanel`, `ShowPCSettings`, `ShowRun` = 1. `ShowVideos`, `ShowRecentDocs`, `StartMenuFavorites`, `ShowNetPlaces`, `ShowNetConn`, `AdminToolsRoot`, `ShowPrinters`, `ShowSetProgramAccessAndDefaults`, `ShowTerminal`, `ShowCommandPrompt` = 0 | curated classic right column | Open-Shell `MenuItems7` (§2.4) |
| `Start_RightPaneIcons=2` | small icons in the right column | skin default |
| `SysTrayClockFormat=3` | clock with seconds | native `clock-sec` |
| `AutoUpdates=0`, `WinkeyFunction=0`, `WelcomeShown=3` | no update check, Win key opens SAB menu | Open-Shell: install without the `Update` feature, keep `WinKey` at its default (Open-Shell menu) |
| `DarkMagic` key | SAB's dark-mode engine for Explorer | native `dark-mode`. No free equivalent needed |

The rest of the image look is native and already in the catalog: `Personalize\AppsUseLightTheme=0`, `SystemUsesLightTheme=0`, `EnableTransparency=1`, `Explorer\Advanced\UseCompactMode=1`, `LaunchTo=1`, `ShowSecondsInSystemClock=1`, `TaskbarMn=0`, `ShowTaskViewButton=0`.

---

## 1. ExplorerBlurMica (frosted File Explorer)

| | |
|---|---|
| Repo | `https://github.com/Maplespe/ExplorerBlurMica` |
| Latest release **[V]** | `2.1.0`, published 2026-10-12, not a pre-release |
| Asset **[V]** | `Release_x64.zip`, 280,822 bytes, `browser_download_url = https://github.com/Maplespe/ExplorerBlurMica/releases/download/2.1.0/Release_x64.zip` |
| API digest **[V]** | `sha256:71f678c2356a11a18f9b1e3935d64e035c4f3db71ecf76ff3d27878694f358d5` |
| Older releases **[V]** | `2.0.1` (2024-02-11, the image's build), `2.0.0`, `1.0.x`. Their assets have **no** `digest` field (`null`) |
| License **[V]** | Repo license LGPL-3.0. From 2.0.0 on the author ships only headers, not the full `.cpp` sources. The 2.1.0 notes object to the DLL being bundled, uncredited, in "self-made packaged systems" |
| Redistribution | XO must **not** ship the DLL. Downloading it at runtime from the official GitHub release is fine. Show credit and a link (author Maplespe, LGPL-3.0, repo URL) in the consent dialog and the About page |
| Architecture | x64 only. On ARM64, skip it |
| Signature **[V]** | the DLL is **unsigned** (Authenticode `NotSigned`), so the hash is the only integrity check |

### 1.1 Source and integrity

- Pinned mode (recommended): `GET https://api.github.com/repos/Maplespe/ExplorerBlurMica/releases/tags/2.1.0`, take the asset whose `name` matches `^Release_x64\.zip$`, download its `browser_download_url`, and require SHA-256 = `71f678c2…f358d5`. XO hard-codes that value: it was read from the API on 2026-11-24.
- Latest mode: `GET …/releases/latest`, same asset regex, and require `assets[].digest` to be present and to match. If `digest` is missing, refuse (older assets do not have one).
- After extracting, check the DLL hash too:
  - 2.0.1 (the image build): `F0FB61E3ABD19EEE67BA486045DA823A62F6B7E99FF4C51375BC280246FA49A5` **[V]**. This was computed from the image and matches the hash quoted in upstream issue #295.
  - 2.1.0: `36B44444FC8AE1C4FDC3A80CDC6B0C0A04CC843984189C17DADF964BCAA9F052`, but this comes only from a user's report in issue #303 **[T]**. Confirm it on the test machine and then pin it.
- Zip layout **[T]**: not inspected. Upstream reports show the DLL under a `Release\` folder (`…\Release_x64\Release\ExplorerBlurMica.dll`). XO should search the zip for `ExplorerBlurMica.dll` by name, reject any path traversal, and ignore the bundled `register.cmd`/`uninstall.cmd` (they self-elevate through VBS, and XO does not run them).

### 1.2 Install (elevated, about 3 s, no reboot)

1. Install folder: `%ProgramFiles%\XO\Look\ExplorerBlurMica\`. Use an admin-only ACL because the DLL is loaded into every Explorer window, so it must not sit somewhere a user can write.
2. Copy `ExplorerBlurMica.dll` there and write `config.ini` (§1.3). XO writes this file itself and does not use the shipped one: the repo's `src/config.ini` defaults to `effect=0` and full white.
3. `"%SystemRoot%\System32\regsvr32.exe" /s "%ProgramFiles%\XO\Look\ExplorerBlurMica\ExplorerBlurMica.dll"` and check exit code 0. XO can also `LoadLibrary` the DLL and call `DllRegisterServer` itself, which avoids a child process.
   What the registration writes **[V, from `module.h`]**:
   - `HKLM\SOFTWARE\Classes\CLSID\{887D3A6A-502E-4AF5-9CE6-D515E12AFE89}\InprocServer32` (default = DLL path)
   - `HKLM\SOFTWARE\Classes\Drive\shellex\FolderExtensions\{887D3A6A-502E-4AF5-9CE6-D515E12AFE89}`

   Since 2.0.0 it loads as a FolderExtension COM object, not a BHO.
4. Restart Explorer (§6.3). New Explorer windows pick up the effect without a restart; windows already open need one.

### 1.3 `config.ini` (exact X-Lite values) **[V]**

```ini
[config]
effect=1
clearAddress=true
clearBarBg=true
clearWinUIBg=true
showLine=false
[light]
r=250
g=250
b=250
a=160
[dark]
r=0
g=0
b=0
a=160
```

Key meanings (README): `effect` 0=Blur (Win11 22H2 and older only), 1=Acrylic, 2=Mica, 3=Blur(Clear), 4=MicaAlt. `clearAddress` clears the address-bar background. `clearBarBg` makes the DLL draw its own scrollbars. `clearWinUIBg` clears the WinUI/XAML toolbar background on Win11. `showLine` is the TreeView/DUI split line. `[light]`/`[dark]` give the RGBA blend colour for each system theme. Encoding: write ASCII with CRLF line endings. After editing the file, only newly opened Explorer windows use it, so no restart is needed for a config change.

### 1.4 Detect "installed and configured"

All four must hold:
- the CLSID `InprocServer32` default equals XO's DLL path,
- the `FolderExtensions\{887D3A6A-…}` key exists,
- the DLL SHA-256 equals the pinned value,
- `config.ini` parses to the values in §1.3.

If the CLSID points somewhere else (a user's own copy), report "installed by someone else" and leave it alone.

### 1.5 Uninstall (elevated)

1. `regsvr32 /u /s "<dir>\ExplorerBlurMica.dll"`.
2. If that fails (upstream issue #252: unregister errors out and Explorer crashes), delete both keys from §1.2 directly.
3. Restart Explorer so the DLL is unloaded.
4. Delete the folder. If the DLL is still locked (another process loaded it through a shell dialog, see issue #295), call `MoveFileEx(…, MOVEFILE_DELAY_UNTIL_REBOOT)` and tell the user it disappears at the next restart.

### 1.6 Risks on 24H2/25H2

- **2.1.0 Explorer deadlock**: issue #303 (open, 2026-11-09, 25H2 26200.8457): Explorer hangs with no crash and has to be killed from Task Manager. It went away after going back to 2.0.1, and that report had `SeparateProcess=1` set. Also issue #278 (open): blur lost after minimize/restore.
- **2.0.1 on recent 25H2**: issue #280 says the effect stopped working after a 25H2 update (26200.8037). 2.1.0 says it "fixed toolbar backgrounds not being cleared on newer Windows 11".
- **Injection into other processes**: issue #295. Because it is a shell extension, the DLL gets loaded by any program that opens shell views. That crashed the NVIDIA App installer (`0xe06d7363`) until it was unregistered. XO should mention this in the "Undo" text.
- **Windhawk conflict**: ExplorerBlurMica uses XAML diagnostics in `explorer.exe`, and only one consumer can use it per process. The Windhawk `windows-11-taskbar-styler` README names ExplorerBlurMica explicitly. With that mod's default `xamlDiagnosticsHandling=alert`, the user gets a **message box**, which breaks the "no manual steps" goal. Do not combine the two (see §3.5).
- **Defender**: an unsigned DLL registered into Explorer can trip heuristics **[T]**. XO must not add Defender exclusions on its own.
- **Recovery**: the README says to hold `Esc` while Explorer starts to skip the extension. Put that tip in XO's help text.

**Version decision [T]**: default to 2.1.0, because it has a GitHub digest and the 25H2 toolbar fixes. Keep 2.0.1 as a pinned fallback (verified by its DLL hash, since that zip has no digest) if the test machine reproduces #303. Make the choice once on the test machine and pin it.

---

## 2. Open-Shell (classic Start menu)

| | |
|---|---|
| Repo | `https://github.com/Open-Shell/Open-Shell-Menu` (MIT **[V]**; redistribution allowed, but XO still downloads at runtime) |
| Latest stable **[V]** | `v4.4.198` (2026-05-12). Asset `OpenShellSetup_4_4_198.exe`, 9,924,608 bytes, digest `sha256:a4d2d4459de55b5e962ba2a14f7bb794170511649138173dfa72949837b48c3f` |
| Newest pre-release **[V]** | `v4.4.202` (2026-10-12). `OpenShellSetup_4_4_202.exe`, 10,126,680 bytes, digest `sha256:00af537f72c052e71cdb55262670913100dbc0de4d038b31b769546dabd183f7` |
| Signing **[V]** | the 4.4.199 notes say binaries are now signed through SignPath, so **4.4.198 is unsigned** and 4.4.199+ is signed. Signer subject **[T]** |
| Asset regex | `^OpenShellSetup_\d+_\d+_\d+\.exe$` (ignore `OpenShellSymbols_*.7z` and `Utility.exe`) |

**Version decision [T]**: pin 4.4.198 (stable). Move to the first signed *stable* release once one exists. 4.4.202 is a candidate if SmartScreen or Defender flags the unsigned 4.4.198 on the test box.

### 2.1 Silent install (elevated) **[V, from `Src/Setup/Setup.cpp` and `Setup.wxs`]**

The exe is a wrapper. It extracts `%ALLUSERSPROFILE%\OpenShellSetup64_4_4_198.msi`, runs `msiexec.exe /i "<msi>" <all of XO's arguments>`, waits, deletes the MSI and returns msiexec's exit code. If the result is 0 and Explorer had died, it restarts Explorer. `/qn`, `/q`, `/quiet` or `/passive` among the arguments also silence the wrapper's own message boxes.

```
OpenShellSetup_4_4_198.exe /qn /norestart ADDLOCAL=StartMenu NOSTART=1 /L*v "C:\ProgramData\XO\logs\openshell-install.log"
```

- Features (`Setup.wxs`): `OpenShell` (parent, `Absent=disallow`, always installed), `ClassicExplorer`, `StartMenu`, `ClassicIE` (Level 2, off by default), `Update`. `ADDLOCAL=StartMenu` installs just the menu plus the parent, so there is **no** auto-updater (this matches SAB's `AutoUpdates=0`) and no Explorer toolbar.
- `NOSTART=1` skips the `LaunchStartMenu` custom action. That action runs `StartMenu.exe` in the installing context, which would be XO's elevated one. XO starts the menu unelevated itself (§2.3).
- It must run elevated. Maintainer, issue #2208: per-machine install cannot elevate when the UI is suppressed.
- Exit codes: 0 ok, 3010 ok but reboot required (treat as success and ask for no reboot), 1602/1603 failure. Wrapper-only codes: 101 OS too old, 103/104/105 resource or hash missing, 107 MSI extract failed, 108 msiexec failed to start.
- What it writes **[V]**: `HKLM\Software\OpenShell\OpenShell` (`Version` DWORD, `Path`, `DefaultLanguage`), `HKLM\…\Run\"Open-Shell Start Menu" = "<Path>StartMenu.exe" -autorun`, the `HKCR\CLSID\{ECD4FC4D-…}\TreatAs` and `{E407B70A-…}` keys, and Start-menu folder shortcuts (`START_MENU_FOLDER=1` by default). Default folder `C:\Program Files\Open-Shell\`.

### 2.2 Configuration without the UI **[V, from `StartMenu.cpp` and `Lib/Settings.cpp`]**

- **Recommended: `StartMenu.exe -xml <file>`**, run **as the interactive user, unelevated**. It imports the XML into `HKCU\Software\OpenShell\StartMenu\Settings`, sets `ShowedStyle2=1` so the first-run style dialog never appears, and sends "reload settings" to the running menu. Exit 1 means a parse error. The path is read with a space-delimited tokenizer, so use a path **without spaces**: `C:\ProgramData\XO\look\openshell-startmenu.xml`.
- Registry layout: per-user `HKCU\Software\OpenShell\StartMenu\Settings`; machine defaults `HKLM\Software\OpenShell\StartMenu` (values directly in the key); locked policies `HKLM|HKCU\Software\Policies\OpenShell\StartMenu`. Writing the registry directly is possible, but the value types for radio settings are not documented. Use `-xml`.
- Export, for building and checking the file: `StartMenu.exe -backup C:\ProgramData\XO\look\export.xml`.
- XML format: a root `<Settings component="StartMenu" version="4.4.198">`. Scalars are written `<Name value="…"/>`. Radio-type ints take the **option name** (for example `MenuStyle value="Win7"`), bools and ints take numbers, and multi-string settings use child `<Line>` elements.

### 2.3 Settings file that best mimics X-Lite's SAB menu

**Skin (updated 2026-11-24).** The default Immersive skin + Aero orb read as dated Windows 7. XO now styles the
menu with the **Fluent-Metro** skin (bonzibudd, GitHub `bonzibudd/Fluent-Metro` v1.5.3) for a modern dark
Windows 11 look, and keeps **Windows 11's own Start button** (`EnableStartButton=0`) instead of painting the
Aero flag over it. Fluent-Metro has **no license file**, so XO never bundles it: `look.cpp`'s
`InstallFluentMetroSkin()` downloads the user's own copy from the author's GitHub release (HTTPS, verified
against a pinned SHA-256: `7d50f7de…f6b868`), unpacks `Fluent-Metro.skin`/`.skin7` into
`C:\Program Files\Open-Shell\Skins`, and selects it. If that download or copy fails, the menu falls back to the
built-in **Immersive** dark skin so Open-Shell still works offline (the old block below). Both share the item
list in §2.4.

Fluent-Metro skin options XO sets (from `SkinDescription` in `Fluent-Metro.skin7`): `DARK_MAIN`, `DARK_SUBMENU`,
`DARK_SEARCH` (forced dark, overriding the skin's `AUTOMODE_*` defaults), `NONE` background (flat single-tone,
not the two-tone split), `FLOATING_BORDER` (the menu floats off the taskbar like Win11's Start), `NEW_ICONS`
(Segoe Fluent), `CURVED_MENUSEL` (rounded selection). **[T]** Verify the look on a real 25H2 box and confirm the
native Start button still opens Open-Shell with `EnableStartButton=0`.

Fallback (built-in Immersive skin) XML:

```xml
<?xml version="1.0"?>
<Settings component="StartMenu" version="4.4.198">
	<MenuStyle value="Win7"/>
	<SkinW7 value="Immersive"/>
	<SkinOptionsW7>
		<Line>LIGHT=0</Line>
		<Line>DARK=1</Line>
		<Line>AUTO=0</Line>
		<Line>USER_IMAGE=0</Line>
		<Line>USER_NAME=0</Line>
		<Line>CENTER_NAME=0</Line>
		<Line>SMALL_ICONS=0</Line>
		<Line>OPAQUE=0</Line>
		<Line>DISABLE_MASK=0</Line>
		<Line>BLACK_TEXT=0</Line>
		<Line>BLACK_FRAMES=0</Line>
		<Line>TRANSPARENT_LESS=0</Line>
		<Line>TRANSPARENT_MORE=1</Line>
	</SkinOptionsW7>
	<EnableStartButton value="0"/>
	<CustomTaskbar value="0"/>
	<RecentPrograms value="Frequent"/>
	<MaxRecentPrograms value="9"/>
	<AllProgramsMetro value="1"/>
	<CascadeAll value="0"/>
	<SearchBox value="Normal"/>
	<SkipMetro value="1"/>
	<MenuItems7>
		<Line>Item1.Command=user_files</Line>
		<Line>Item1.Settings=NOEXPAND</Line>
		<Line>Item2.Command=user_documents</Line>
		<Line>Item2.Settings=NOEXPAND</Line>
		<Line>Item3.Command=user_pictures</Line>
		<Line>Item3.Settings=NOEXPAND</Line>
		<Line>Item4.Command=user_music</Line>
		<Line>Item4.Settings=NOEXPAND</Line>
		<Line>Item5.Command=user_videos</Line>
		<Line>Item5.Settings=ITEM_DISABLED</Line>
		<Line>Item6.Command=downloads</Line>
		<Line>Item6.Settings=NOEXPAND</Line>
		<Line>Item7.Command=separator</Line>
		<Line>Item8.Command=favorites</Line>
		<Line>Item8.Settings=ITEM_DISABLED</Line>
		<Line>Item9.Command=recent_documents</Line>
		<Line>Item9.Settings=ITEM_DISABLED</Line>
		<Line>Item10.Command=computer</Line>
		<Line>Item10.Settings=NOEXPAND</Line>
		<Line>Item11.Command=network</Line>
		<Line>Item11.Settings=ITEM_DISABLED</Line>
		<Line>Item12.Command=network_connections</Line>
		<Line>Item12.Settings=ITEM_DISABLED</Line>
		<Line>Item13.Command=separator</Line>
		<Line>Item14.Command=pc_settings</Line>
		<Line>Item14.Settings=TRACK_RECENT</Line>
		<Line>Item15.Command=control_panel</Line>
		<Line>Item15.Settings=TRACK_RECENT</Line>
		<Line>Item16.Command=admin</Line>
		<Line>Item16.Settings=TRACK_RECENT|ITEM_DISABLED</Line>
		<Line>Item17.Command=devices</Line>
		<Line>Item17.Settings=ITEM_DISABLED</Line>
		<Line>Item18.Command=defaults</Line>
		<Line>Item18.Settings=ITEM_DISABLED</Line>
		<Line>Item19.Command=help</Line>
		<Line>Item19.Settings=ITEM_DISABLED</Line>
		<Line>Item20.Command=run</Line>
		<Line>Item21.Command=apps</Line>
		<Line>Item21.Settings=ITEM_DISABLED</Line>
		<Line>Item22.Command=windows_security</Line>
	</MenuItems7>
</Settings>
```

Where these names come from **[V]**: the setting and radio names are from `g_Settings[]` in `StartMenuDLL/SettingsUI.cpp`, the item commands from `g_DefaultStartMenu781` (the Win 8.1+ default), and the `Immersive` skin options from `Skins/Immersive7/SkinDescription.txt`. Skins installed in Win7 style: `Windows Aero`, `Windows 8`, `Midnight`, `Metro`, `Metallic`, `Classic Skin`, `Immersive`. `Midnight` is the dark-glass alternative.

Still to confirm **[T]**:
1. The `SkinOptionsW7` line format (`NAME=0|1`). Build the file once in the UI on the test machine, export it with `-backup`, and ship that exported file.
2. Whether `TRANSPARENT_MORE` gets close to SAB's alpha 101.

### 2.4 Apply sequence (as the interactive user, unelevated)

1. Write the XML.
2. Run `"<Path>StartMenu.exe" -xml C:\ProgramData\XO\look\openshell-startmenu.xml` and wait (exit 0 means ok).
3. Run `"<Path>StartMenu.exe" -autorun` to start the menu now. At later logons the HKLM Run key starts it.
4. If the menu was already running, run `StartMenu.exe -reloadsettings`.

No reboot is needed. Explorer only needs a restart if the start button does not appear (the menu hooks Explorer when it starts).

### 2.5 Win11 / 25H2 behaviour

- It works on 25H2: the maintainers and contributors test on 26200 (PR #2547 says "Tested on Windows 11 25H2"). Open crash or freeze reports exist (#2529 search freeze, #2536 Send-to freeze, #2509 turned out to be WindowBlinds).
- **Centered taskbar [V, from `StartMenuDLL.cpp`]**: the replacement orb is placed at the monitor's left edge, shifted 6 px to cover the native button when that button is at the left. With the native taskbar **centered**, the orb sits alone at the far left and the native Start glyph stays in the centered group. PR #2547 (hide the native glyph using XAML) is **not merged** in any release. So XO must apply `taskbar-left` (`TaskbarAl=0`) together with Open-Shell, which is also the X-Lite look. The Win key and clicks on the native button still open Open-Shell (`WinKey` and `MouseClick` default to the classic menu) **[T]**.
- `CustomTaskbar` (taskbar colour, opacity, texture) is left **off**: its effect on the Win11 XAML taskbar is unreliable, and it would fight with Windhawk.

### 2.6 Detect

- Installed: `HKLM\Software\OpenShell\OpenShell\Version` exists, `<Path>StartMenu.exe` exists, and the Uninstall entry with `DisplayName` = `Open-Shell` is present.
- Configured: `HKCU\Software\OpenShell\StartMenu\Settings` has `MenuStyle` and `SkinW7` set as in §2.3 (compare against the `-backup` export) and `ShowedStyle2=1`.
- Running: a `StartMenu.exe` process exists in the user session.

### 2.7 Uninstall (elevated)

1. Enumerate `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*` for `DisplayName == "Open-Shell"`. The key name is the per-version ProductCode GUID; the UpgradeCode is fixed.
2. Run `msiexec.exe /x {ProductCode} /qn /norestart /L*v C:\ProgramData\XO\logs\openshell-uninstall.log`. The `CloseStartMenu` custom action shuts the menu down first.
3. Optionally delete `HKCU\Software\OpenShell` and `%AppData%\OpenShell`.
4. Restart Explorer if the taskbar shows a leftover orb.
5. Watch for the known failure where Explorer is not restarted after the installer stops it (#2070). XO's §6.3 restart step covers it.

---

## 3. Windhawk (mod platform), optional

| | |
|---|---|
| Repo | `https://github.com/ramensoftware/windhawk` (GPL-3.0 **[V]**). Mods come from `https://github.com/ramensoftware/windhawk-mods`; each mod has its own license |
| Latest stable **[V]** | `v1.7.3` (2025-12-08). `windhawk_setup.exe`, 11,570,480 bytes, digest `sha256:5116cc1703384aac88b8d7a3b57f172aea5da32b6df7355fb2f8247d23813c8f`. Offline variant `windhawk_setup_offline.exe` digest `sha256:4d93016570f982326eebdfc9068e924ff21f6448534ea32672bb4c1d52a8193b` |
| Latest pre-release **[V]** | `2.0.0-alpha.8` (2026-10-25). `windhawk_setup.exe`, 18,375,288 bytes, digest `sha256:7327471e2d93a8c58481321cce546632adb146cf125d17d7144d0e7d2a064967` (offline: `sha256:c0d5435cb12001bdaf1e349ec562591a134d532f2fb910a2b81f9964341978a2`) |
| `releases/latest` | returns 1.7.3. To get 2.0, use `GET /repos/ramensoftware/windhawk/releases/tags/2.0.0-alpha.8`. The 2.0 tags have no `v` prefix |
| Asset regex | `^windhawk_setup\.exe$` |

### 3.1 Can mods be installed non-interactively?

- **Windhawk 1.7.3: no reliable way [V].** There is no CLI. Mods are compiled or downloaded by the UI into `%ProgramData%\Windhawk\…` and registered under `HKLM\SOFTWARE\Windhawk\Engine\Mods\<id>`, and that layout is internal. The `windhawk://` links only arrived in 2.0.0-alpha.6. Do not try to fake the storage.
- **Windhawk 2.0 (alpha.1 and later): yes [V].** It ships `windhawk-cli.exe` next to `windhawk.ini` in the install folder. Commands, from `src/windhawk-core/cli/src/args.rs`:
  - `windhawk-cli mod install <id> [<version>] [--disabled] [--no-precompiled]` downloads a precompiled mod from the repository by default
  - `mod enable|disable|remove <id>` (`remove` needs `--yes`), `mod list [--enabled]`, `mod show <id>`
  - `mod settings set <id> key=value [key=value…]` (atomic, validated against the mod's declared settings); `mod settings write <id> <file.json>`; `mod settings get <id>`; `mod settings defaults <id>`
  - `mod config set <id> <field> <values…>`. Fields: `loggingEnabled`, `debugLoggingEnabled`, `includeCustom`, `excludeCustom`, `includeExcludeCustomOnly`, `patternsMatchCriticalSystemProcesses`, `updatesDisabledForVersion`
  - global flags `--json`, `--yes`, `--quiet`, `--app-root <dir>`; `data export|import` (backup and restore)
  - **Must run elevated** for a non-portable install: storage writes fail with "run this command as administrator".
  - Exit codes: 0 ok, 1 generic, 2 usage, 3 app root not found, 4 mod not installed, 5 not in repo, 6 repo unreachable, 7 compile failed, 8 restart required, 11 I/O, 12 registry, 16 mod nuked by catalog.

**Decision**: Windhawk is an **optional, "experimental" add-on** in XO, enabled only with 2.0.x and the CLI. If XO has to use 1.7.3, the most it can automate is a silent install of Windhawk itself. It then shows a one-time "open Windhawk and install these mods" checklist with the mod ids, which counts as a manual step, so 1.7.3 is not used for the one-click button. Re-evaluate when 2.0 goes stable: switch the asset source to `releases/latest` and require a `^v?2\.` tag.

### 3.2 Silent install / uninstall

- Install (elevated): `windhawk_setup.exe /S /STANDARD`. `/PORTABLE` gives a portable install. These are the NSIS-style switches the Chocolatey package uses for 1.7.3 **[C]**; they are still **[T]** for 2.0 alphas. Default folder `C:\Program Files\Windhawk\`, data in `HKLM\SOFTWARE\Windhawk` and `%ProgramData%\Windhawk` **[V, CLI storage code: default registry root `HKLM\SOFTWARE\Windhawk`]**.
- Uninstall (elevated): find the Uninstall entry whose `DisplayName` starts with `Windhawk` and run its `UninstallString` with `/S` **[C]**. Then optionally delete `%ProgramData%\Windhawk` and `HKLM\SOFTWARE\Windhawk` (mods, settings and the symbol cache, which can be large).
- Detect: the Uninstall entry exists, `<dir>\windhawk-cli.exe` exists, and `windhawk-cli --json mod list --enabled` lists the mod ids from §3.3 with the expected settings (`mod settings get <id> --json`).

### 3.3 Mods that reproduce the X-Lite look **[V, from mod source headers]**

| Purpose | Mod id | Version (2026-11-24) | Targets | Settings |
|---|---|---|---|---|
| SAB-like translucent taskbar | `windows-11-taskbar-styler` | 1.11.2 (m417z) | `explorer.exe`, x64 | `theme=TranslucentTaskbar` (alternatives: `WindowGlass`, `Windows7`, `TintedGlass`) |
| Explorer acrylic (instead of ExplorerBlurMica) | `translucent-windows` | 1.8.2 (Undisputed00x) | `*` by default | `BackgroundEffects.type=acrylicblur`, `BackgroundEffects.AccentBlurBehind=A0000000` (ARGB, about X-Lite's dark `a=160`) **[T: flat key spelling]**. Limit it to Explorer with `mod config set translucent-windows includeCustom explorer.exe` and `mod config set translucent-windows includeExcludeCustomOnly true` **[T]** |
| WinUI parts of the new Explorer (needed with Translucent Windows; its FAQ says so) | `windows-11-file-explorer-styler` | 1.7.2 (m417z) | `explorer.exe` | `theme=Translucent Explorer11` |
| (Not in the bundle) Start menu restyle | `windows-11-start-menu-styler` | 1.8 | StartMenuExperienceHost | Not needed when Open-Shell replaces Start |

Example (elevated, from `C:\Program Files\Windhawk\`):

```
windhawk-cli --quiet mod install windows-11-taskbar-styler 1.11.2
windhawk-cli --quiet mod settings set windows-11-taskbar-styler theme=TranslucentTaskbar xamlDiagnosticsHandling=block
```

`xamlDiagnosticsHandling=block` is set so that no message box ever appears; see §3.5.

Pin the mod versions (the `<version>` argument). Windhawk otherwise offers mod updates, and that is the user's business after setup. The mod binaries come from Windhawk's own repository and signing chain; XO does not hash them.

### 3.4 Restart

Mods load into running processes, so no Explorer restart is needed for the taskbar styler **[T]**. Windhawk installs a service and starts itself in the tray at logon.

### 3.5 Conflicts

- `windows-11-taskbar-styler` and ExplorerBlurMica both use XAML diagnostics in `explorer.exe`, and only one consumer is allowed. The mod README names ExplorerBlurMica, and its default `alert` setting shows a message box. **Never install both.** In "Windhawk mode", Explorer translucency comes from `translucent-windows` plus `windows-11-file-explorer-styler`, not from ExplorerBlurMica.
- Whether the two m417z stylers (taskbar and file explorer) co-exist without an alert **[T]**. They are by the same author and both offer the `xamlDiagnosticsHandling` setting. Set `block` on the taskbar styler and test.
- Open-Shell's HWND orb drawn over a restyled XAML taskbar: some themes move the native Start button, so the orb can be misplaced **[T]**. Use only `TranslucentTaskbar`, which does not change the layout.
- Defender: the Chocolatey scan for 1.7.3 shows 1–5 AV engine detections (global injection) **[C]**.
- Taskbar and Explorer XAML change in cumulative updates, which breaks styler themes until the mod is updated. Issue #280 on ExplorerBlurMica reports the same black bar under Windhawk.

---

## 4. Everything (voidtools)

| | |
|---|---|
| Current version **[V]** | 1.4.1.1032 (1.5.0.1424b is beta, not used). The image has 1.4.1.895 |
| URL pattern **[V]** | `https://www.voidtools.com/Everything-<ver>.x64-Setup.exe` (NSIS). Also available: `.x64.en-US-Setup.exe`, `.x64.msi`, `.x64.zip` |
| Hash list **[V]** | `https://www.voidtools.com/Everything-<ver>.sha256` (sha256sum format) |
| Pinned SHA-256 **[V]** | `Everything-1.4.1.1032.x64-Setup.exe` = `c42efad041d4c0bb4d4ac97ae7cbe89f153ec1fe078772392e749c7f5d5282d3`; `Everything-1.4.1.1032.x64.en-US-Setup.exe` = `97b057cb3211192f0c821e0a7bf602c6b6a4173f7595a22d6174c03d2b4d301f`; `Everything-1.4.1.1032.x64.zip` = `698df475ec44e638f66f1b6a32d28fea613cec78d3b6310e6abe53431eeb940c`; the `Everything.exe` inside, x64 = `f191f756996a14a11e5445fa7103d302efd510cf2fbf920e6c0c8ed51d512e36` |
| Signature | the image's `Search.exe` is Authenticode-signed `CN=David Carpenter` **[V]**. Also check the signer on the downloaded setup **[T]** |
| License **[V]** | `https://www.voidtools.com/License.txt`: MIT-style ("use, copy, modify, merge, publish, distribute…") plus the PCRE BSD notice. Redistribution and automated download are allowed. Keep the notice |

Integrity: pin the version and the hash in XO. A "latest" mode can scrape `https://www.voidtools.com/downloads/` for `Everything-(1\.4\.1\.\d+)\.x64-Setup\.exe`, fetch the matching `.sha256` over HTTPS from the same origin, and also require a valid Authenticode signature from the same signer as the pinned build.

### 4.1 Silent install (elevated) **[C, from the voidtools forum thread "Install options and deployment"]**

```
Everything-1.4.1.1032.x64-Setup.exe /S -install-options "-app-data -disable-run-as-admin -install-service -install-start-menu-shortcuts -uninstall-desktop-shortcut -uninstall-run-on-system-startup -uninstall-efu-association -uninstall-folder-context-menu -uninstall-url-protocol -install-language 1033" /D=C:\Program Files\Everything
```

- `/S` must come straight after the exe name. `/D=` must be **last and unquoted**.
- Vendor defaults when no options are given: `-app-data -disable-run-as-admin -install-efu-association -uninstall-folder-context-menu -install-run-on-system-startup -install-service -install-desktop-shortcut -install-start-menu-shortcuts -uninstall-url-protocol`. The command above changes them to match X-Lite's "on-demand, no autostart, no desktop icon" setup. The service is kept so NTFS indexing works without UAC (X-Lite's portable copy ran as the built-in Admin).
- A language prompt under `/S` was reported on some builds. Use the `.x64.en-US-Setup.exe` variant or `-install-language 1033` **[T]**.
- Optional per-user options (run unelevated after install, not inside `-install-options`): `"C:\Program Files\Everything\Everything.exe" -disable-update-notification -no-choose-volumes` **[C]**.
- MSI alternative (only documented for 1.5): `msiexec /i … /qn EVERYTHING_SERVICE=1 START_ON_STARTUP=0 DESKTOP_SHORTCUT=0 …`. Not used for 1.4.

The "search replacement" part of the look: X-Lite disabled `WSearch` and gave the user `Search.exe`. XO should not disable Windows Search as part of this button; it only installs Everything.

### 4.2 Detect

- Installed: the Uninstall entry `DisplayName` starts with `Everything`, `C:\Program Files\Everything\Everything.exe` exists, its file version is at least the pinned one, and the `Everything` service exists **[T: service name]**.
- Configured: settings live in `%APPDATA%\Everything\Everything.ini` because of `-app-data`.

### 4.3 Uninstall (elevated)

- Run `"<InstallLocation>\Uninstall.exe" /S` (NSIS) **[C/T]**, or the vendor-documented `"<dir>\Everything.exe" -uninstall "C:\Program Files\Everything"`.
- User data: `Everything.exe -uninstall-user` (run as the user before removal), or delete `%APPDATA%\Everything`.
- No reboot.

Risks: low. It is a signed, mature 1.4 branch. The service is extra attack surface, which is why the service-less portable mode is offered as an "advanced" option.

---

## 5. Classic Calculator: **skip**

The image's `calc1.exe` is Winaero's "Old Classic Calculator" (`win7games.com`). It repackages Microsoft's Windows 7 `calc.exe`. The author says to "use the EULA from Windows 7", publishes no hash, and has no stable versioned URL or license that allows automated redistribution. There is no reputable free and open replacement that is a faithful match. Stock 25H2 already has the Store Calculator, which X-Lite removed and XO does not. XO should not download any calculator. Optionally, XO can link to the vendor page in the "Extras" text.

---

## 6. Recommended default bundle: "Set up the X-Lite look"

**Default (fully automatable, stable releases only):**
1. Native `P_LOOK` tweaks (`dark-mode`, `taskbar-left`, `clock-sec`, transparency on)
2. Everything 1.4.1.1032
3. Open-Shell 4.4.198 Start Menu with the §2.3 XML
4. ExplorerBlurMica 2.1.0 (or the 2.0.1 fallback) with the §1.3 config

**Optional "Experimental: translucent taskbar (Windhawk 2.0 pre-release)" checkbox, off by default.** It installs Windhawk 2.0 with `windows-11-taskbar-styler` (`TranslucentTaskbar`). When it is checked, XO **replaces** ExplorerBlurMica with `translucent-windows` (scoped to `explorer.exe`) plus `windows-11-file-explorer-styler` (`Translucent Explorer11`), because of the XAML-diagnostics conflict.

### 6.1 Consent dialog (the one click)

List each tool with:
- its version,
- its publisher and license,
- its download host (github.com, voidtools.com),
- what it changes: Explorer extension, Start menu, background service.

Add the ExplorerBlurMica credit line. One "Install and apply" button. Every later step runs without prompts. XO's elevated helper is already running, so there is no extra UAC prompt.

### 6.2 Order of operations

1. **Preflight**:
   - The build is 26100 or later and the edition is not Server.
   - Note the architecture: ARM64 skips ExplorerBlurMica.
   - No conflicting shell: StartAllBack, ExplorerPatcher, Start11 or StartIsBack must not be present (check the Uninstall entries and `HKCU\Software\StartIsBack`). If one is, skip Open-Shell and say why.
   - There is free disk space and github.com and voidtools.com are reachable.
   - Create a restore point if XO's policy allows it.
   - Write an undo manifest (`C:\ProgramData\XO\look\state.json`) that records what was there before.
2. **Download everything first** into `C:\ProgramData\XO\look\dl\` (admin-only ACL). Verify every SHA-256 (and the Authenticode signer where one exists) before installing anything. Abort the whole run on any mismatch.
3. **Native tweaks**: `dark-mode`, `taskbar-left`, `clock-sec`, `EnableTransparency=1`. These must come before Open-Shell, which assumes a left-aligned taskbar.
4. **Everything**: elevated silent install (§4.1), then the per-user options unelevated.
5. **Open-Shell**: elevated silent install (§2.1, `NOSTART=1`), then unelevated `-xml` import and `-autorun` (§2.4).
6. **ExplorerBlurMica**: elevated copy, write `config.ini`, register (§1.2). Or, in Windhawk mode: Windhawk silent install, then `windhawk-cli` mod installs and settings (§3.3).
7. **One Explorer restart** (§6.3).
8. **Verify**: run every detector (§1.4, §2.6, §3.2, §4.2). Update the undo manifest. Report per-tool success or failure. A failed tool is rolled back on its own and does not undo the others.

### 6.3 Restarting Explorer safely

Do this from XO's **unelevated** process so Explorer never starts elevated:

1. Post `WM_QUIT`, or use the Restart Manager on `explorer.exe`. Fall back to `taskkill /f /im explorer.exe`.
2. Wait for the process to exit.
3. Start `%WINDIR%\explorer.exe` with `ShellExecute` under the user token.
4. Check after 10 s that `Shell_TrayWnd` exists. If not, start it once more and tell the user.

### 6.4 "Remove the X-Lite look" (reverse order)

1. ExplorerBlurMica unregister (or Windhawk: `mod remove` each mod with `--yes`, then the Windhawk uninstaller)
2. Open-Shell `msiexec /x`
3. Everything uninstall
4. Explorer restart
5. Revert the native tweaks from the manifest
6. Delete `C:\ProgramData\XO\look\`

Only remove tools that XO's manifest says XO installed. Tools the user already had are left alone.

### 6.5 Automation summary

| Step | Fully automatable? |
|---|---|
| ExplorerBlurMica download, verify, register, config, uninstall | Yes. Hash pinned; uninstall has a registry fallback |
| Open-Shell install, settings, uninstall | Yes (`/qn ADDLOCAL=StartMenu NOSTART=1`, `-xml`, `msiexec /x`) |
| Everything install, options, uninstall | Yes (`/S -install-options … /D=`). Language prompt **[T]** |
| Windhawk 2.0 + mods | Yes, but only through the **pre-release** `windhawk-cli`; `/S /STANDARD` **[C/T]** |
| Windhawk 1.7.3 mods | **No**: needs the user to install the mods in the UI. Not used |
| Classic Calculator | Skipped |

### 6.6 Values still to verify on the 25H2 test machine

1. ExplorerBlurMica 2.1.0 zip layout and the DLL SHA-256 (`36B44444…F052` comes from a user report), and whether #303 (the Explorer hang) reproduces. That decides 2.1.0 vs 2.0.1.
2. The Open-Shell `SkinOptionsW7` line format and the look of `Immersive` + `DARK` + `TRANSPARENT_MORE` (confirm with a `-backup` export); whether clicking the native Start button opens Open-Shell; the 4.4.198 SmartScreen/Defender result (unsigned); the signer name from 4.4.199 on.
3. Windhawk 2.0 installer switches (`/S /STANDARD`); the `translucent-windows` flat setting keys; whether the two m417z stylers co-exist without an alert; the Open-Shell orb over the styled taskbar; AV detections.
4. Everything: whether `/S` shows the language prompt, the service name, `Uninstall.exe /S`, and the setup's Authenticode signer.
5. Whether Explorer needs a restart after Open-Shell starts with `NOSTART=1` plus `-autorun`.
