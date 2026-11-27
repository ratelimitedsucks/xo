# XO curated extras — sources

Companion to `src/catalog_extras.cpp` (`xo::add_extras`). These are Windows 11 24H2/25H2 (build 26100/26200) tweaks that the X-Lite "Optimum 11 25H2" image does **not** apply. Every registry value was checked against `analysis/TWEAK-INVENTORY.md`, `analysis/X-LITE-RECON.md` (§4, §11), `xlite-optimizer/src/tweaks.rs` and the image's own policy/NTUSER/SOFTWARE hive dumps: none is set by X-Lite (details under "Overlap notes").

Research date: 2026-11-24. "Pro" in the notes means the policy is documented as honoured on Windows 11 Pro; Enterprise/Education-only policies were left out.

Confidence: **high** = Microsoft documents the exact key/value/data (or it is a long-standing, widely verified setting); **medium** = value is documented but its 25H2 applicability, edition support or exact effect still needs a check on a real 25H2 machine.

Short links used below:

- `CSP-WAI` https://learn.microsoft.com/en-us/windows/client-management/mdm/policy-csp-windowsai
- `CSP-PRIV` https://learn.microsoft.com/en-us/windows/client-management/mdm/policy-csp-privacy
- `CSP-EXP` https://learn.microsoft.com/en-us/windows/client-management/mdm/policy-csp-experience
- `CSP-SEARCH` https://learn.microsoft.com/en-us/windows/client-management/mdm/policy-csp-search
- `CSP-START` https://learn.microsoft.com/en-us/windows/client-management/mdm/policy-csp-start
- `EDGE/<Name>` https://learn.microsoft.com/en-us/deployedge/microsoft-edge-browser-policies/<name> (lower-case policy name)
- `OFFICE-PRIV` https://learn.microsoft.com/en-us/microsoft-365-apps/privacy/manage-privacy-controls
- `MS-CONN` https://learn.microsoft.com/en-us/windows/privacy/manage-connections-from-windows-operating-system-components-to-microsoft-services

## Tweaks (51 researched; 50 in the catalog)

`language-list-off` was later dropped from the catalog because X-Lite's own `lang-list` sets the identical value (HttpAcceptLanguageOptOut=1); its row is kept below for the record.

| id | setting (hive\key → value = data) | source | min build | confidence |
|---|---|---|---|---|
| recall-off | HKLM\SOFTWARE\Policies\Microsoft\Windows\WindowsAI → DisableAIDataAnalysis=1, AllowRecallEnablement=0 | CSP-WAI (Pro; 26100.3915+) | 26100 | high |
| click-to-do-off | HKLM\SOFTWARE\Policies\Microsoft\Windows\WindowsAI → DisableClickToDo=1 | CSP-WAI (Pro; page still lists "Insider" as applicable OS) | 26100 | medium |
| copilot-policy-off | HKCU\Software\Policies\Microsoft\Windows\WindowsCopilot → TurnOffWindowsCopilot=1 | CSP-WAI (user scope, deprecated) | 0 | high |
| paint-ai-off | HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Policies\Paint → DisableCocreator=1, DisableImageCreator=1, DisableGenerativeFill=1 | CSP-WAI (22621.4870+ / 26100.3360+) | 22621 | high |
| notepad-ai-off | HKLM\SOFTWARE\Policies\WindowsNotepad → DisableAIFeatures=1 | https://learn.microsoft.com/en-us/windows/client-management/manage-notepad | 22621 | high |
| ai-models-deny | HKLM\SOFTWARE\Policies\Microsoft\Windows\AppPrivacy → LetAppsAccessSystemAIModels=2 (Force Deny) | Intune 25H2 settings list https://techcommunity.microsoft.com/blog/intunecustomersuccess/microsoft-intune-settings-catalog-updated-to-support-new-windows-11-version-25h2/4462927 ; 0/1/2 = user/allow/deny convention of every AppPrivacy policy in CSP-PRIV | 26100 | medium |
| edge-ai-off | HKLM\SOFTWARE\Policies\Microsoft\Edge → GenAILocalFoundationalModelSettings=1, EdgeHistoryAISearchEnabled=0 | EDGE/GenAILocalFoundationalModelSettings, EDGE/EdgeHistoryAISearchEnabled | 0 | high |
| edge-sidebar-off | HKLM\SOFTWARE\Policies\Microsoft\Edge → HubsSidebarEnabled=0 | EDGE/HubsSidebarEnabled (not applied to MSA-signed profiles) | 0 | high (value) |
| advertising-id-policy | HKLM\SOFTWARE\Policies\Microsoft\Windows\AdvertisingInfo → DisabledByGroupPolicy=1 | CSP-PRIV DisableAdvertisingId; MS-CONN §18.1 | 0 | high |
| activity-history-off | HKLM\SOFTWARE\Policies\Microsoft\Windows\System → EnableActivityFeed=0, PublishUserActivities=0, UploadUserActivities=0 | CSP-PRIV; MS-CONN (Activity History) | 0 | high |
| online-speech-off | HKLM\SOFTWARE\Policies\Microsoft\InputPersonalization → AllowInputPersonalization=0 | CSP-PRIV AllowInputPersonalization | 0 | high |
| typing-data-off | HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Policies\TextInput → AllowLinguisticDataCollection=0 | https://learn.microsoft.com/en-us/windows/client-management/mdm/policy-csp-textinput | 0 | high |
| feedback-prompts-off | HKLM\SOFTWARE\Policies\Microsoft\Windows\DataCollection → DoNotShowFeedbackNotifications=1 | CSP-EXP; MS-CONN (Feedback & diagnostics) | 0 | high |
| tailored-suggestions-policy | HKCU\Software\Policies\Microsoft\Windows\CloudContent → DisableThirdPartySuggestions=1, DisableTailoredExperiencesWithDiagnosticData=1 | CSP-EXP (both user-scope, Pro) | 0 | high |
| account-notifications-off | HKCU\Software\Policies\Microsoft\Windows\CurrentVersion\AccountNotifications → DisableAccountNotifications=1 | https://learn.microsoft.com/en-us/windows/client-management/mdm/policy-csp-notifications | 26100 | high |
| start-promos-off | HKCU\...\Explorer\Advanced → Start_IrisRecommendations=0 (revert: delete) | https://www.elevenforum.com/t/enable-or-disable-tips-shortcuts-new-apps-and-more-on-start-in-windows-11.14346 | 22621 | medium |
| start-web-recs-off | HKLM\Software\Policies\Microsoft\Windows\Explorer → HideRecommendedPersonalizedSites=1 | CSP-START; https://learn.microsoft.com/en-us/windows/configuration/start/policy-settings | 22621 | high |
| settings-tips-off | HKLM\Software\Microsoft\Windows\CurrentVersion\Policies\Explorer → AllowOnlineTips=0 | https://learn.microsoft.com/en-us/windows/client-management/mdm/policy-csp-settings (ControlPanel.admx) | 0 | high |
| web-search-off | HKCU\Software\Policies\Microsoft\Windows\Explorer → DisableSearchBoxSuggestions=1 | Policy is Microsoft's ("Turn off display of recent search entries", WindowsExplorer.admx); its Bing-in-Start effect is community-verified: https://woshub.com/disable-web-search-windows-start-menu/ , https://pureinfotech.com/disable-search-web-results-windows-11/ | 0 | medium |
| search-highlights-off | HKLM\SOFTWARE\Policies\Microsoft\Windows\Windows Search → EnableDynamicContentInWSB=0 | CSP-SEARCH AllowSearchHighlights | 0 | high |
| cloud-search-off | HKLM\SOFTWARE\Policies\Microsoft\Windows\Windows Search → AllowCloudSearch=0 | CSP-SEARCH AllowCloudSearch | 0 | high |
| search-location-off | HKLM\SOFTWARE\Policies\Microsoft\Windows\Windows Search → AllowSearchToUseLocation=0 | CSP-SEARCH; MS-CONN | 0 | high |
| find-my-device-off | HKLM\SOFTWARE\Policies\Microsoft\FindMyDevice → AllowFindMyDevice=0 | CSP-EXP; MS-CONN | 0 | high |
| language-list-off | HKCU\Control Panel\International\User Profile → HttpAcceptLanguageOptOut=1 (revert: delete) | MS-CONN §18.1 | 0 | high |
| cloud-clipboard-off | HKLM\SOFTWARE\Policies\Microsoft\Windows\System → AllowCrossDeviceClipboard=0 | CSP-PRIV | 0 | high |
| lockscreen-widgets-off | HKLM\SOFTWARE\Policies\Microsoft\Dsh → DisableWidgetsOnLockScreen=1 | https://learn.microsoft.com/en-us/windows/client-management/mdm/policy-csp-newsandinterests (Pro; page says Insider, Intune lists it as a 25H2 setting) | 26100 | medium |
| edge-telemetry-off | HKLM\SOFTWARE\Policies\Microsoft\Edge → DiagnosticData=0, PersonalizationReportingEnabled=0, UserFeedbackAllowed=0 | EDGE/DiagnosticData, EDGE/PersonalizationReportingEnabled, EDGE/UserFeedbackAllowed | 0 | high |
| office-telemetry-off | HKCU\Software\Policies\Microsoft\office\common\clienttelemetry → SendTelemetry=3 (note: no "16.0" in this path) | OFFICE-PRIV ("Control privacy settings by editing the registry") | 0 | high |
| office-feedback-off | HKCU\Software\Policies\Microsoft\office\16.0\common\feedback → Enabled=0, SurveyEnabled=0 | Office ADMX (office16.admx, Privacy\Trust Center), mirror: https://admx-offsec-nl.pages.dev/policy/microsoftoffice/microsoft-office-2016/privacy/trust-center/allow-users-to-submit-feedback-to-microsoft/ | 0 | medium |
| office-optional-cx-off | HKCU\Software\Policies\Microsoft\office\16.0\common\privacy → ControllerConnectedServicesEnabled=2 | OFFICE-PRIV | 0 | high |
| office-content-cx-off | HKCU\Software\Policies\Microsoft\office\16.0\common\privacy → UserContentDisabled=2 | OFFICE-PRIV | 0 | high |
| game-dvr-off | HKLM\SOFTWARE\Policies\Microsoft\Windows\GameDVR → AllowGameDVR=0 | https://learn.microsoft.com/en-us/windows/client-management/mdm/policy-csp-applicationmanagement | 0 | high |
| edge-background-off | HKLM\SOFTWARE\Policies\Microsoft\Edge → StartupBoostEnabled=0, BackgroundModeEnabled=0 | EDGE/StartupBoostEnabled, EDGE/BackgroundModeEnabled | 0 | high |
| folder-discovery-off | HKCU\Software\Classes\Local Settings\Software\Microsoft\Windows\Shell\Bags\AllFolders\Shell → FolderType="NotSpecified" (REG_SZ; revert: delete) | https://learn.microsoft.com/en-us/answers/a/7008529 ; https://www.thewindowsclub.com/disable-folder-type-discovery-in-file-explorer-in-windows-11 | 0 | medium |
| taskbar-end-task | HKCU\...\Explorer\Advanced\TaskbarDeveloperSettings → TaskbarEndTask=1 (revert: delete) | https://www.elevenforum.com/t/enable-or-disable-end-task-in-taskbar-by-right-click-in-windows-11.14325/ (feature from 22631.2715) | 22631 | high |
| start-recommended-hide | HKLM\Software\Policies\Microsoft\Windows\Explorer → HideRecommendedSection=1 | CSP-START (Pro listed); Pro only honours it with the redesigned Start (late-2025 24H2/25H2 updates) per https://www.thurrott.com/?p=338369 | 26100 | medium |
| mouse-accel-off | HKCU\Control Panel\Mouse → MouseSpeed="0", MouseThreshold1="0", MouseThreshold2="0" (revert "1","6","10" = image/Windows defaults) | SPI_SETMOUSE semantics: https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-systemparametersinfow | 0 | high |
| sticky-keys-hotkey-off | HKCU\Control Panel\Accessibility\StickyKeys → Flags="506" (revert "510" = default; 510 minus SKF_HOTKEYACTIVE 0x4) | https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-stickykeys | 0 | high |
| explorer-recent-off | HKCU\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer → ShowRecent=0, ShowFrequent=0, ShowCloudFilesInQuickAccess=0 (revert: delete) | Folder Options privacy boxes; https://www.elevenforum.com/t/enable-or-disable-show-files-from-office-com-in-file-explorer-home-in-windows-11.6886/ | 0 | high |
| explorer-gallery-hide | HKCU\Software\Classes\CLSID\{e88865ea-0e1c-4e20-9aa6-edcd0212c87c} → System.IsPinnedToNameSpaceTree=0 (revert: delete key) | https://learn.microsoft.com/en-us/answers/a/7182843 ; https://www.elevenforum.com/t/add-or-remove-gallery-in-file-explorer-navigation-pane-in-windows-11.14178/ | 22621 | high |
| explorer-home-hide | HKCU\Software\Classes\CLSID\{f874310e-b6b7-47dc-bc84-b9e6b38f5903} → System.IsPinnedToNameSpaceTree=0 (revert: delete key) | https://www.elevenforum.com/t/add-or-remove-home-in-navigation-pane-of-file-explorer-in-windows-11.2449/ | 22621 | medium |
| edge-promos-off | HKLM\SOFTWARE\Policies\Microsoft\Edge → HideFirstRunExperience=1, ShowRecommendationsEnabled=0, ShowMicrosoftRewards=0 | EDGE/HideFirstRunExperience, EDGE/ShowRecommendationsEnabled, EDGE/ShowMicrosoftRewards | 0 | high |
| edge-shopping-off | HKLM\SOFTWARE\Policies\Microsoft\Edge → EdgeShoppingAssistantEnabled=0 | EDGE/EdgeShoppingAssistantEnabled | 0 | high |
| edge-newtab-content-off | HKLM\SOFTWARE\Policies\Microsoft\Edge → NewTabPageContentEnabled=0 | EDGE/NewTabPageContentEnabled | 0 | high |
| onedrive-block | HKLM\SOFTWARE\Policies\Microsoft\Windows\OneDrive → DisableFileSyncNGSC=1 | MS-CONN §16; System CSP DisableOneDriveFileSync | 0 | high |
| teams-app-remove | AppX `MSTeams` (all users + deprovision) | Microsoft's removable-app list for 25H2: https://support.microsoft.com/en-us/servicing/os/windows/docs/2025/08/policy-based-removal-of-pre-installed-microsoft-store-apps | 22000 | high |
| linkedin-app-remove | AppX `7EE7776C.LinkedInforWindows` | PFN example in https://patchmypc.com/blog/remove-default-microsoft-store-app-packages-windows11-25h2/ | 22000 | medium |
| delivery-p2p-off | HKLM\SOFTWARE\Policies\Microsoft\Windows\DeliveryOptimization → DODownloadMode=0 | https://learn.microsoft.com/en-us/windows/deployment/do/waas-delivery-optimization-reference (100 = Bypass is deprecated on Windows 11) | 0 | high |
| driver-updates-off | HKLM\SOFTWARE\Policies\Microsoft\Windows\WindowsUpdate → ExcludeWUDriversInQualityUpdate=1 | https://learn.microsoft.com/en-us/windows/client-management/mdm/policy-csp-update | 0 | high |
| remote-assistance-off | HKLM\SOFTWARE\Policies\Microsoft\Windows NT\Terminal Services → fAllowToGetHelp=0 | https://learn.microsoft.com/en-us/windows/client-management/mdm/policy-csp-remoteassistance | 0 | high |
| long-paths-on | HKLM\SYSTEM\CurrentControlSet\Control\FileSystem → LongPathsEnabled=1 (revert 0) | https://learn.microsoft.com/en-us/windows/win32/fileio/maximum-file-path-limitation | 0 | high |

All registry values are REG_DWORD unless noted. Policies revert by deleting the value (`F_REVERT_DELETES`); the non-policy ones carry an explicit revert to the Windows default.

### Overlap notes

- No value above is written by X-Lite (checked by script against `tweaks.rs` and the image's `policies.json`, `sw-microsoft.json`, `ntuser-default.json`, `ntuser-admin.json`).
- `HttpAcceptLanguageOptOut=1` exists only in the image's pre-built **Admin** profile, not in the Default profile, and is not in the inventory docs; XO's extra applies it per user. If the X-Lite port also ports admin-only values, drop one of the two.
- Mouse and Sticky Keys values exist in the image only at their Windows defaults ("1/6/10", "510"), which are the revert values used here.
- Several extras are stronger policy versions of X-Lite's per-user switches (tailored experiences, website recommendations, search) — different keys, same intent; applying both is harmless.
- Keys shared with X-Lite but different value names: `Policies\Microsoft\Windows\System` (X-Lite: EnableSmartScreen), `Policies\Microsoft\Dsh` (AllowNewsAndInterests), `Policies\Microsoft\Windows\Explorer` (NoUseStoreOpenWith), `CurrentVersion\Policies\Explorer` (Explorer restrictions, SettingsPageVisibility), `WindowsUpdate` (NoAutoUpdate / version pin).

## Researched and deliberately left out

| item | reason |
|---|---|
| Classic right-click menu (`{86ca1aa0-…}\InprocServer32` override) | Broken by the November 2026 cumulative update KB5132061 on 24H2/25H2 (redesigned menu ignores it): https://pureinfotech.com/?p=193538 |
| Settings agent (DisableSettingsAgent), RemoveMicrosoftCopilotApp, Recall deny-lists/storage limits | Enterprise/Education only (CSP-WAI). |
| Windows Spotlight policies (DisableWindowsSpotlightFeatures, …OnActionCenter, …OnSettings, …WelcomeExperience, ConfigureWindowsSpotlight, DisableSpotlightCollectionOnDesktop) | Enterprise/Education only (CSP-EXP). Lock-screen Spotlight is already off through X-Lite's RotatingLockScreen values. |
| DisableCloudOptimizedContent, DisableConsumerAccountStateContent, DisableSoftLanding (Windows tips) | Enterprise/Education only (CSP-EXP). Note: X-Lite's own DisableWindowsConsumerFeatures is also Enterprise/Education-only and does nothing on Pro. |
| DoNotUseWebResults / ConnectedSearchUseWeb, DisableWebSearch | ConnectedSearchUseWeb is Enterprise/Education only (CSP-SEARCH); DisableWebSearch is a Cortana-era value. DisableSearchBoxSuggestions used instead. |
| Remove Default Microsoft Store packages policy | Enterprise/Education 25H2 only. |
| Copilot taskbar button (ShowCopilotButton), Edge Copilot toolbar icon (Microsoft365CopilotChatIconEnabled), Edge Commercial Writing (ComposeInlineEnabled), CopilotPageContext | Button removed in 24H2 (Copilot is an app); the Edge policies only apply to Entra ID (work) profiles. |
| AI actions in File Explorer, agentic features | No Pro-applicable policy found. |
| Microsoft.BingSearch app removal | Treated by Windows as an integral search component (Microsoft Q&A: cannot be uninstalled normally); Microsoft added an official Bing on/off switch in KB5120998 (Aug 2026) whose registry value is not documented yet. |
| Microsoft Family, StartExperiencesApp, WidgetsPlatformRuntime, CrossDevice removal | Package presence/role on 25H2 Pro not verifiable, or they are runtimes other features depend on. |
| Office "Allow the use of connected experiences" (DisconnectedState=2), DownloadContentDisabled | Kills almost every cloud feature including co-authoring; download-content one has little privacy value. |
| LimitDiagnosticLogCollection, LimitDumpCollection, AllowDeviceNameInDiagnosticData | Only matter when optional diagnostic data is on; X-Lite sets AllowTelemetry=0. |
| AppCompat AITEnable=0 / DisableInventory=1 | Microsoft: no effect when CEIP is off, which X-Lite already does (CEIPEnable=0). |
| DisableOneSettingsDownloads | Also stops Windows downloading feature/config settings; side effects not documented well enough. |
| Typing insights (Input\Settings\InsightsEnabled) | Local-only statistics, no privacy gain. |
| Feedback frequency (Siuf\Rules), HKCU advertising ID, startup delay (StartupDelayInMSec), MenuShowDelay, power throttling, Task View, search box, launch to This PC, file extensions/hidden files | Already set by X-Lite (some only in its Default/Admin profile hives). |
| Search box style / Task View policies (ConfigureSearchOnTaskbarMode, HideTaskViewButton) | Same end-state as X-Lite's user values; would only add a lock. |
| No auto-restart with logged-on users (NoAutoRebootWithLoggedOnUsers) | Microsoft: legacy policy, not applicable to Windows 11 (https://learn.microsoft.com/en-us/windows/deployment/update/waas-restart). |
| Optional updates / CFR opt-out (AllowOptionalContent) | ADMX maps it to SetAllowOptionalContent plus an enum; the "don't receive" encoding could not be confirmed. |
| Active-hours policy (SetActiveHours/ActiveHoursStart/End) | Value names not shown in the CSP mapping; not verified this session. |
| Block new Outlook / Dev Home auto-install (delete UScheduler_Oobe\OutlookUpdate / DevHomeUpdate) | One-way key deletion with no clean revert. |
| Fullscreen optimizations (GameDVR_FSEBehaviorMode etc.) | No reliable evidence of a gain with modern flip-model games; per-game checkbox exists. |
| NetworkThrottlingIndex, SystemResponsiveness, Win32PrioritySeparation, Nagle/TcpAckFrequency, HwSchMode, memory compression off | Snake oil or hardware-dependent; no solid evidence. |
| Memory integrity / VBS off for gaming | Real but small gain; lowers security and a fixed revert could turn HVCI on for PCs that never had it. |
| Phone Link policy (EnableMmx), background apps policy (LetAppsRunInBackground) | Not verified this session / same effect as X-Lite's GlobalUserDisabled. |
| Spotlight "Learn about this picture" desktop icon (HideDesktopIcons CLSID) | Undocumented; the matching policy (DisableSpotlightCollectionOnDesktop) is Enterprise/Education only. |
