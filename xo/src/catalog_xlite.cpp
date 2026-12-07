// XO — X-Lite "Optimum 11 25H2 Pro v2" tweak catalog.
//
// Every entry reproduces something the X-Lite image, its SetupComplete.cmd or its PhoenixOS toolkit
// really does, verified against the offline hives (analysis/*.json, extracted/idx1|idx2/hives) and
// analysis/X-LITE-RECON.md. Entries that X-Lite did not do are labelled Source::Microsoft/Community.
// Stock start types / values used in reverts come from the index-2 (Defender On) hive, keys with a
// 2024-04-01 (untouched Microsoft base) timestamp, or a stock Windows baseline. See docs/CATALOG-AUDIT.md.
#include "catalog_dsl.h"

#include <string>
#include <vector>

namespace xo
{
    void add_xlite(std::vector<Tweak>& out)
    {
        using namespace xo::dsl;

        // ---- key paths used more than once ---------------------------------------------------
        constexpr const char* K_MM        = R"(SYSTEM\CurrentControlSet\Control\Session Manager\Memory Management)";
        constexpr const char* K_PREFETCH  = R"(SYSTEM\CurrentControlSet\Control\Session Manager\Memory Management\PrefetchParameters)";
        constexpr const char* K_DESKTOP   = R"(Control Panel\Desktop)";
        constexpr const char* K_RUN       = R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Run)";
        constexpr const char* K_RUN_OFF   = R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Run\AutorunsDisabled)";
        constexpr const char* K_FW        = R"(SYSTEM\CurrentControlSet\Services\SharedAccess\Parameters\FirewallPolicy\)";
        constexpr const char* K_DBG       = R"(SOFTWARE\Classes\DesktopBackground\Shell\)";
        constexpr const char* K_WU_UX     = R"(SOFTWARE\Microsoft\WindowsUpdate\UX\Settings)";
        constexpr const char* K_MMCSS     = R"(SOFTWARE\Microsoft\Windows NT\CurrentVersion\Multimedia\SystemProfile)";
        constexpr const char* K_GAMES     = R"(SOFTWARE\Microsoft\Windows NT\CurrentVersion\Multimedia\SystemProfile\Tasks\Games)";
        constexpr const char* K_POL_WINSYS = R"(SOFTWARE\Policies\Microsoft\Windows\System)";

        auto path = [](const char* a, const char* b) { return std::string(a) + b; };

        // =====================================================================================
        // PRIVACY
        // =====================================================================================
        out.push_back({
            .id = "telemetry", .name = "Turn off telemetry",
            .summary = "Diagnostic data policy set to the lowest allowed level",
            .details = "Sets the AllowTelemetry policy to 0. Home and Pro treat this as Required (basic) diagnostic data; only Enterprise and Education go lower. Set in the image's HKLM policies.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(LM, POL_DATACOLLECTION, "AllowTelemetry", 0) },
        });
        out.push_back({
            .id = "ceip", .name = "Turn off CEIP",
            .summary = "Opts out of the Customer Experience Improvement Program",
            .details = "Sets the SQMClient CEIPEnable policy to 0 so Windows stops collecting CEIP usage data. Set in the image's HKLM policies.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(LM, R"(SOFTWARE\Policies\Microsoft\SQMClient\Windows)", "CEIPEnable", 0) },
        });
        out.push_back({
            .id = "consumer", .name = "Block suggested app installs",
            .summary = "Stops Windows silently installing promoted consumer apps",
            .details = "Sets the DisableWindowsConsumerFeatures policy. Windows honors it fully only on Enterprise and Education; on Pro the suggestions tweak does most of the work. Set in the image's HKLM policies.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(LM, POL_CLOUDCONTENT, "DisableWindowsConsumerFeatures", 1) },
        });
        out.push_back({
            .id = "tailored", .name = "Turn off tailored experiences",
            .summary = "Diagnostic data is not used for personalized tips and ads",
            .details = "Sets TailoredExperiencesWithDiagnosticDataEnabled to 0 for the current user. Set in the image's default and Admin user profiles.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Privacy)", "TailoredExperiencesWithDiagnosticDataEnabled", 0) },
        });
        out.push_back({
            .id = "cdm", .name = "Turn off Windows suggestions",
            .summary = "No Start or Settings suggestions, silent app installs or Spotlight tips",
            .details = "Zeroes 13 ContentDeliveryManager switches the image sets: pre-installed and silent app installs, Spotlight lock screen and its tips, Start and Settings suggestions. The lock screen stops rotating Spotlight pictures. Set in the image's default and Admin user profiles.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = {
                reg(CU, CDM, "FeatureManagementEnabled", 0),
                reg(CU, CDM, "PreInstalledAppsEnabled", 0),
                reg(CU, CDM, "SilentInstalledAppsEnabled", 0),
                reg(CU, CDM, "SoftLandingEnabled", 0),
                reg(CU, CDM, "SystemPaneSuggestionsEnabled", 0),
                reg(CU, CDM, "SubscribedContent-310093Enabled", 0),
                reg(CU, CDM, "SubscribedContent-314563Enabled", 0),
                reg(CU, CDM, "SubscribedContent-338388Enabled", 0),
                reg(CU, CDM, "SubscribedContent-338389Enabled", 0),
                reg(CU, CDM, "SubscribedContent-338393Enabled", 0),
                reg(CU, CDM, "SubscribedContent-353694Enabled", 0),
                reg(CU, CDM, "SubscribedContent-353696Enabled", 0),
                reg(CU, CDM, "SubscribedContent-353698Enabled", 0),
            },
        });
        out.push_back({
            .id = "lockscreen-spotlight", .name = "Turn off Spotlight on lock screen",
            .summary = "The lock screen keeps your own picture instead of rotating Spotlight images and tips",
            .details = "Sets RotatingLockScreenEnabled and RotatingLockScreenOverlayEnabled to 0, part of the image's content-delivery block. Kept apart from Windows suggestions because it visibly changes a lock screen you may have chosen.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = {
                reg(CU, CDM, "RotatingLockScreenEnabled", 0),
                reg(CU, CDM, "RotatingLockScreenOverlayEnabled", 0),
            },
        });
        out.push_back({
            .id = "cdm-oem", .name = "Block OEM preinstalled apps",
            .summary = "Stops OEM-promoted apps from being installed for this user",
            .details = "Sets OemPreInstalledAppsEnabled to 0. X-Lite zeroed every other content-delivery switch but left this one on in both profiles, so this is a community addition that completes their intent.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::Community,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(CU, CDM, "OemPreInstalledAppsEnabled", 0) },
        });
        out.push_back({
            .id = "bgapps", .name = "Turn off background apps",
            .summary = "Store apps cannot run in the background",
            .details = "Sets GlobalUserDisabled for the current user, so Store apps (mail, chat, Phone Link) stop syncing and sending notifications while closed. Set in the image's default and Admin user profiles.",
            .cat = Category::Privacy, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .presets = P_PRIVACY | P_PERFORMANCE, .flags = F_REVERT_DELETES,
            .apply = { reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\BackgroundAccessApplications)", "GlobalUserDisabled", 1) },
        });
        out.push_back({
            .id = "inking", .name = "Turn off inking and typing data",
            .summary = "No implicit ink/typing collection, contact harvesting or typing insights",
            .details = "Restricts implicit ink and text collection, stops harvesting contacts for the input dictionary, clears the personalization privacy acceptance and turns off typing insights (TIPC). Set in the image's default and Admin user profiles.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_ESSENTIALS | P_PRIVACY,
            .apply = {
                reg(CU, R"(SOFTWARE\Microsoft\InputPersonalization)", "RestrictImplicitInkCollection", 1),
                reg(CU, R"(SOFTWARE\Microsoft\InputPersonalization)", "RestrictImplicitTextCollection", 1),
                reg(CU, R"(SOFTWARE\Microsoft\InputPersonalization\TrainedDataStore)", "HarvestContacts", 0),
                reg(CU, R"(SOFTWARE\Microsoft\Personalization\Settings)", "AcceptedPrivacyPolicy", 0),
                reg(CU, R"(SOFTWARE\Microsoft\input\TIPC)", "Enabled", 0),
            },
            // Not policies: the Windows defaults are explicit values, so deleting them would leave the features off.
            .revert = {
                reg(CU, R"(SOFTWARE\Microsoft\InputPersonalization)", "RestrictImplicitInkCollection", 0),
                reg(CU, R"(SOFTWARE\Microsoft\InputPersonalization)", "RestrictImplicitTextCollection", 0),
                reg(CU, R"(SOFTWARE\Microsoft\InputPersonalization\TrainedDataStore)", "HarvestContacts", 1),
                reg(CU, R"(SOFTWARE\Microsoft\Personalization\Settings)", "AcceptedPrivacyPolicy", 1),
                regDel(CU, R"(SOFTWARE\Microsoft\input\TIPC)", "Enabled"),
            },
        });
        out.push_back({
            .id = "diagtrack", .name = "Disable telemetry service",
            .summary = "Connected User Experiences and Telemetry (DiagTrack) disabled",
            .details = "Disables and stops DiagTrack, the service that uploads diagnostic data; revert sets it back to Automatic. Disabled in the image's SYSTEM hive.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_ESSENTIALS | P_PRIVACY,
            .apply  = { svc("DiagTrack", START_DISABLED, true) },
            .revert = { svc("DiagTrack", START_AUTO) },
        });
        out.push_back({
            .id = "wer", .name = "Turn off error reporting",
            .summary = "Windows Error Reporting service disabled and policy off",
            .details = "Disables WerSvc and sets the Windows Error Reporting Disabled policy, so crash reports are not sent to Microsoft and Reliability Monitor shows no problem reports. Both are set in the image.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_ESSENTIALS | P_PRIVACY,
            .apply  = {
                svc("WerSvc", START_DISABLED, true),
                reg(LM, R"(SOFTWARE\Policies\Microsoft\Windows\Windows Error Reporting)", "Disabled", 1),
            },
            .revert = {
                svc("WerSvc", START_MANUAL),
                regDel(LM, R"(SOFTWARE\Policies\Microsoft\Windows\Windows Error Reporting)", "Disabled"),
            },
        });
        out.push_back({
            .id = "location", .name = "Turn off location",
            .summary = "Geolocation service disabled and location access denied",
            .details = "Disables lfsvc, sets the system-wide location consent to Deny and turns off the Location Notifications task. Maps, weather, Find my device and automatic time zone lose your location. All three are in the image (it deleted the task).",
            .cat = Category::Privacy, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .presets = P_PRIVACY,
            .apply  = {
                svc("lfsvc", START_DISABLED, true),
                regSz(LM, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\CapabilityAccessManager\ConsentStore\location)", "Value", "Deny"),
                taskOff(R"(Microsoft\Windows\Location\Notifications)"),
            },
            .revert = {
                svc("lfsvc", START_MANUAL),
                regSz(LM, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\CapabilityAccessManager\ConsentStore\location)", "Value", "Allow"),
                taskOn(R"(Microsoft\Windows\Location\Notifications)"),
            },
        });
        out.push_back({
            .id = "adid", .name = "Turn off advertising ID",
            .summary = "Apps cannot use your advertising ID for personalized ads",
            .details = "Sets AdvertisingInfo Enabled to 0 for the current user. Set in the image's Admin profile.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_ESSENTIALS | P_PRIVACY,
            .apply  = { reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\AdvertisingInfo)", "Enabled", 0) },
            .revert = { reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\AdvertisingInfo)", "Enabled", 1) },
        });
        out.push_back({
            .id = "lang-list", .name = "Hide language list from sites",
            .summary = "Websites cannot read your language list for local content",
            .details = "Sets HttpAcceptLanguageOptOut for the current user. The image applies it through a RunOnce entry in its default profile.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(CU, R"(Control Panel\International\User Profile)", "HttpAcceptLanguageOptOut", 1) },
        });
        out.push_back({
            .id = "feedback-never", .name = "Never ask for feedback",
            .summary = "Windows stops showing feedback surveys",
            .details = "Sets the feedback frequency (Siuf NumberOfSIUFInPeriod) to 0, the Never choice in Settings. Set in the image's default and Admin user profiles.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(CU, R"(SOFTWARE\Microsoft\Siuf\Rules)", "NumberOfSIUFInPeriod", 0) },
        });
        out.push_back({
            .id = "suggested-actions", .name = "Turn off suggested actions",
            .summary = "No action pop-up when you copy a phone number or a date",
            .details = "Disables the SmartClipboard suggested-actions feature, which inspects copied text, for the current user. Set in the image's default profile.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\SmartActionPlatform\SmartClipboard)", "Disabled", 1) },
        });
        out.push_back({
            .id = "lock-toasts", .name = "Hide notifications on lock screen",
            .summary = "Notifications and reminders stay off the lock screen",
            .details = "Turns off notifications above the lock screen, including critical ones, for the current user. Set in the image's Admin profile.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = {
                reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Notifications\Settings)", "NOC_GLOBAL_SETTING_ALLOW_TOASTS_ABOVE_LOCK", 0),
                reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Notifications\Settings)", "NOC_GLOBAL_SETTING_ALLOW_CRITICAL_TOASTS_ABOVE_LOCK", 0),
                reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\PushNotifications)", "LockScreenToastEnabled", 0),
            },
        });
        out.push_back({
            .id = "trackprogs", .name = "Stop tracking app launches",
            .summary = "Start no longer records which apps you open most",
            .details = "Sets Start_TrackProgs to 0 (Settings > Privacy > General), which also empties the most-used list in Start. Set in the image's default and Admin user profiles.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES | F_EXPLORER,
            .apply = { reg(CU, EXP_ADVANCED, "Start_TrackProgs", 0) },
        });
        out.push_back({
            .id = "no-scoobe", .name = "Stop setup reminders",
            .summary = "No 'Let's finish setting up your device' screens after updates",
            .details = "Sets ScoobeSystemSettingEnabled to 0 so Windows stops pushing Microsoft account, OneDrive and Microsoft 365 setup screens. Set in the image's default and Admin user profiles.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\UserProfileEngagement)", "ScoobeSystemSettingEnabled", 0) },
        });

        // =====================================================================================
        // SCHEDULED TASKS
        // =====================================================================================
        out.push_back({
            .id = "ceip-tasks", .name = "Turn off telemetry tasks",
            .summary = "Disables the compatibility appraiser, CEIP and usage-insight tasks",
            .details = "Disables six data-collection tasks: Compatibility Appraiser, ProgramDataUpdater, AitAgent, CEIP Consolidator, UsageAndQualityInsights and NetTrace GatherNetworkInfo. The image deleted these task files; XO disables them instead so the change can be undone, and skips any that 25H2 does not have.",
            .cat = Category::Tasks, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_ESSENTIALS | P_PRIVACY,
            .apply = {
                taskOff(R"(Microsoft\Windows\Application Experience\Microsoft Compatibility Appraiser)"),
                taskOff(R"(Microsoft\Windows\Application Experience\ProgramDataUpdater)"),
                taskOff(R"(Microsoft\Windows\Application Experience\AitAgent)"),
                taskOff(R"(Microsoft\Windows\Customer Experience Improvement Program\Consolidator)"),
                taskOff(R"(Microsoft\Windows\UsageAndQualityInsights\UsageAndQualityInsights-MaintenanceTask)"),
                taskOff(R"(Microsoft\Windows\NetTrace\GatherNetworkInfo)"),
            },
            .revert = {
                taskOn(R"(Microsoft\Windows\Application Experience\Microsoft Compatibility Appraiser)"),
                taskOn(R"(Microsoft\Windows\Application Experience\ProgramDataUpdater)"),
                taskOn(R"(Microsoft\Windows\Application Experience\AitAgent)"),
                taskOn(R"(Microsoft\Windows\Customer Experience Improvement Program\Consolidator)"),
                taskOn(R"(Microsoft\Windows\UsageAndQualityInsights\UsageAndQualityInsights-MaintenanceTask)"),
                taskOn(R"(Microsoft\Windows\NetTrace\GatherNetworkInfo)"),
            },
        });
        out.push_back({
            .id = "maint-tasks", .name = "Turn off WinSAT benchmark",
            .summary = "The Windows System Assessment task no longer runs",
            .details = "Disables the Maintenance WinSAT task that benchmarks the PC during idle maintenance. The image deleted it; XO disables it so it can be undone.",
            .cat = Category::Tasks, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE,
            .apply  = { taskOff(R"(Microsoft\Windows\Maintenance\WinSAT)") },
            .revert = { taskOn(R"(Microsoft\Windows\Maintenance\WinSAT)") },
        });
        out.push_back({
            .id = "auto-maintenance", .name = "Turn off automatic maintenance",
            .summary = "Windows no longer runs its daily idle maintenance window",
            .details = "Sets MaintenanceDisabled, which stops scheduled maintenance such as drive optimization (TRIM), disk cleanup, Store app updates and diagnostics. Run Optimize Drives by hand now and then. Set in the image.",
            .cat = Category::Tasks, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE, .flags = F_REVERT_DELETES,
            .apply = { reg(LM, R"(SOFTWARE\Microsoft\Windows NT\CurrentVersion\Schedule\Maintenance)", "MaintenanceDisabled", 1) },
        });

        // =====================================================================================
        // SERVICES
        // =====================================================================================
        out.push_back({
            .id = "wsearch", .name = "Disable Windows Search indexer",
            .summary = "WSearch disabled, so files are no longer indexed in the background",
            .details = "Disables and stops the indexer. Start and File Explorer search still work but are slower and skip file contents; Outlook and other apps that rely on the index lose search. The image disables it and ships Everything as a replacement.",
            .cat = Category::Services, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE,
            .apply  = { svc("WSearch", START_DISABLED, true) },
            .revert = { svc("WSearch", START_AUTO) },
        });
        out.push_back({
            .id = "sysmain", .name = "Disable SysMain",
            .summary = "No app preloading (SuperFetch) into memory",
            .details = "Disables and stops SysMain. App launches can be a little slower on hard disks, with little difference on SSDs. X-Lite's SetupComplete.cmd runs 'sc config sysmain start= disabled' at first boot; the image hive itself still has it Automatic.",
            .cat = Category::Services, .tier = Tier::Aggressive, .src = Source::XLiteSetup,
            .presets = P_PERFORMANCE,
            .apply  = { svc("SysMain", START_DISABLED, true) },
            .revert = { svc("SysMain", START_AUTO) },
        });
        out.push_back({
            .id = "dosvc", .name = "Make Delivery Optimization manual",
            .summary = "DoSvc starts only when Windows Update needs it",
            .details = "Changes DoSvc from Automatic (delayed) to Manual; updates still download, but the service is not kept running for peer-to-peer sharing. Set in the image and re-applied by SetupComplete.cmd, which runs as SYSTEM; on some builds only SYSTEM may change this service.",
            .cat = Category::Services, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .apply  = { svc("DoSvc", START_MANUAL) },
            .revert = { svc("DoSvc", START_AUTO) },
        });
        out.push_back({
            .id = "mapsbroker", .name = "Set Maps Manager to manual",
            .summary = "Downloaded Maps Manager no longer starts at boot",
            .details = "Changes MapsBroker from Automatic (delayed) to Manual; offline maps still update when a maps app asks. Set in the image's SYSTEM hive.",
            .cat = Category::Services, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE,
            .apply  = { svc("MapsBroker", START_MANUAL) },
            .revert = { svc("MapsBroker", START_AUTO) },
        });
        out.push_back({
            .id = "spooler", .name = "Set Print Spooler to manual",
            .summary = "Print Spooler no longer starts at boot",
            .details = "Changes Spooler from Automatic to Manual. Printing, Print to PDF and printer discovery do not work until the service is started (the toolkit printing switch does that). Set in the image's SYSTEM hive.",
            .cat = Category::Services, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .apply  = { svc("Spooler", START_MANUAL) },
            .revert = { svc("Spooler", START_AUTO) },
        });
        out.push_back({
            .id = "misc-svc", .name = "Turn off niche services",
            .summary = "BranchCache and RPC Locator disabled, Beep driver set to manual",
            .details = "Disables PeerDistSvc (BranchCache, a corporate WAN cache) and RpcLocator (a legacy RPC name service) and sets the Beep driver to load on demand. Set in the image's SYSTEM hive; the other services the old catalog grouped here are already disabled on stock 24H2/25H2 or moved to Turn off SmartScreen.",
            .cat = Category::Services, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE, .flags = F_REBOOT,
            .apply  = {
                svc("PeerDistSvc", START_DISABLED, true),
                svc("RpcLocator", START_DISABLED, true),
                svc("Beep", START_MANUAL),
            },
            .revert = {
                svc("PeerDistSvc", START_MANUAL),
                svc("RpcLocator", START_MANUAL),
                svc("Beep", START_SYSTEM),
            },
        });
        out.push_back({
            .id = "fontcache", .name = "Disable Font Cache service",
            .summary = "Windows Font Cache service disabled",
            .details = "Disables and stops FontCache. Apps then build font data themselves, which can slow the first start of font-heavy apps. Set in the image's SYSTEM hive.",
            .cat = Category::Services, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE,
            .apply  = { svc("FontCache", START_DISABLED, true) },
            .revert = { svc("FontCache", START_AUTO) },
        });
        out.push_back({
            .id = "bitlocker-svc", .name = "Disable BitLocker service",
            .summary = "BitLocker Drive Encryption service disabled",
            .details = "Disables BDESVC. Encrypted drives still unlock at boot, but BitLocker and device encryption cannot be turned on or off, suspended or have their recovery keys backed up until it is re-enabled. Set in the image's SYSTEM hive.",
            .warning = "If this PC uses BitLocker or device encryption, back up the recovery key first; firmware updates that need BitLocker suspended may then ask for it.",
            .cat = Category::Services, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .apply  = { svc("BDESVC", START_DISABLED, true) },
            .revert = { svc("BDESVC", START_MANUAL) },
        });
        out.push_back({
            .id = "svc-demand", .name = "Set background services to manual",
            .summary = "WMI, diagnostics, sync host and container filter start on demand",
            .details = "Changes Winmgmt, DPS, OneSyncSvc and the wcifs filter driver from Automatic to Manual; each starts when something asks for it. OneSyncSvc is a per-user service template, so its instances change at the next sign-in. Set in the image's SYSTEM hive.",
            .cat = Category::Services, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE, .flags = F_REBOOT,
            .apply  = {
                svc("Winmgmt", START_MANUAL),
                svc("DPS", START_MANUAL),
                svc("OneSyncSvc", START_MANUAL),
                svc("wcifs", START_MANUAL),
            },
            .revert = {
                svc("Winmgmt", START_AUTO),
                svc("DPS", START_AUTO),
                svc("OneSyncSvc", START_AUTO),
                svc("wcifs", START_AUTO),
            },
        });
        out.push_back({
            .id = "lanmanserver", .name = "Set file sharing to manual",
            .summary = "SMB server (LanmanServer) no longer starts at boot",
            .details = "Changes LanmanServer from Automatic to Manual, so this PC does not share folders or printers until the service is started. Opening shares on other PCs is not affected. Set in the image.",
            .cat = Category::Services, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE, .flags = F_REBOOT,
            .apply  = { svc("LanmanServer", START_MANUAL) },
            .revert = { svc("LanmanServer", START_AUTO) },
        });
        out.push_back({
            .id = "del-xbox-svc", .name = "Delete Xbox game monitoring",
            .summary = "Removes the xbgm service",
            .details = "Deletes the xbgm (Xbox Game Monitoring) service key; some Xbox and Game Pass features may stop working. Deleted in the image.",
            .warning = "One-way: only a repair install of Windows brings the service back.",
            .cat = Category::Services, .tier = Tier::Destructive, .src = Source::XLiteImage,
            .flags = F_REBOOT,
            .apply = { svcDelete("xbgm") },
        });
        out.push_back({
            .id = "del-legacy-svc", .name = "Delete legacy services",
            .summary = "Removes the AllJoyn Router, Fax and Perception (spectrum) services",
            .details = "Deletes the AJRouter, Fax and spectrum service keys, so faxing and mixed-reality features stop working. Deleted in the image (it also lacks irmon, which stock 25H2 does not have anyway).",
            .warning = "One-way: only a repair install of Windows brings these services back.",
            .cat = Category::Services, .tier = Tier::Destructive, .src = Source::XLiteImage,
            .flags = F_REBOOT,
            .apply = { svcDelete("AJRouter"), svcDelete("Fax"), svcDelete("spectrum") },
        });
        out.push_back({
            .id = "spooler-toggle", .name = "Turn off printing",
            .summary = "Disables the Print Spooler (PhoenixOS SpoolerSVC OFF)",
            .details = "Disables and stops the Print Spooler like the toolkit's SpoolerSVC OFF.cmd; revert sets it to Automatic and starts it like SpoolerSVC ON.cmd (the Printing Enabler shortcut). Printing and Print to PDF do not work while it is off.",
            .cat = Category::Services, .tier = Tier::Aggressive, .src = Source::XLiteToolkit,
            .flags = F_TOOLKIT,
            .apply  = { svc("Spooler", START_DISABLED, true) },
            .revert = {
                svc("Spooler", START_AUTO),
                ps("Start-Service -Name Spooler", "Start the Print Spooler"),
            },
        });

        // =====================================================================================
        // SECURITY
        // =====================================================================================
        out.push_back({
            .id = "smartscreen", .name = "Turn off SmartScreen",
            .summary = "SmartScreen policy off and phishing-protection services disabled",
            .details = "Sets the EnableSmartScreen policy to 0 and disables the Web Threat Defense services behind Enhanced Phishing Protection (webthreatdefusersvc is a per-user template). The image also deletes smartscreen.exe, which XO does not do.",
            .warning = "Downloaded programs and phishing sites are no longer checked.",
            .cat = Category::Security, .tier = Tier::Destructive, .src = Source::XLiteImage,
            .flags = F_REBOOT,
            .apply  = {
                reg(LM, K_POL_WINSYS, "EnableSmartScreen", 0),
                svc("webthreatdefsvc", START_DISABLED),
                svc("webthreatdefusersvc", START_DISABLED),
            },
            .revert = {
                regDel(LM, K_POL_WINSYS, "EnableSmartScreen"),
                svc("webthreatdefsvc", START_MANUAL),
                svc("webthreatdefusersvc", START_AUTO),
            },
        });
        out.push_back({
            .id = "defender-off", .name = "Turn off Microsoft Defender",
            .summary = "Disables the Defender antivirus, network inspection and EDR services",
            .details = "Sets WinDefend, WdFilter, WdBoot, WdNisDrv, WdNisSvc, Sense and SecurityHealthService to Disabled, exactly the difference between the image's Defender Off and Defender On editions. Revert restores the stock start types.\n\nXO cannot do this on a running Windows: these services are OS-protected (protected-process + TrustedInstaller-locked keys), so the change is refused even as administrator and even with Tamper Protection off \xE2\x80\x94 which is why X-Lite disabled them offline, while servicing the image. To turn Defender off on an already-installed system, use a dedicated tool such as Sordum Defender Control (sordum.org): turn Tamper Protection off in Windows Security first, then let that tool toggle Defender.",
            .warning = "Leaves the PC without antivirus. Defender's services are protected: on a running Windows this is refused even with Tamper Protection off (X-Lite did it offline, in the image). XO reports it as blocked by Windows; use Sordum Defender Control to do it on a running system. Defender platform updates may also switch it back on.",
            .cat = Category::Security, .tier = Tier::Destructive, .src = Source::XLiteImage,
            .flags = F_REBOOT,
            .apply  = {
                svc("WinDefend", START_DISABLED),
                svc("WdFilter", START_DISABLED),
                svc("WdBoot", START_DISABLED),
                svc("WdNisDrv", START_DISABLED),
                svc("WdNisSvc", START_DISABLED),
                svc("Sense", START_DISABLED),
                svc("SecurityHealthService", START_DISABLED),
            },
            .revert = {
                svc("WinDefend", START_AUTO),
                svc("WdFilter", START_BOOT),
                svc("WdBoot", START_BOOT),
                svc("WdNisDrv", START_MANUAL),
                svc("WdNisSvc", START_MANUAL),
                svc("Sense", START_MANUAL),
                svc("SecurityHealthService", START_MANUAL),
            },
        });
        out.push_back({
            .id = "securityhealth", .name = "Hide Windows Security alerts",
            .summary = "No Windows Security tray icon and no security notifications",
            .details = "Moves the SecurityHealth tray entry from Run to Run\\AutorunsDisabled, as the image does, and sets the policy that hides all Windows Security notifications. Protection itself keeps running.",
            .warning = "You will not see threat or protection-off alerts.",
            .cat = Category::Security, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .apply  = {
                regDel(LM, K_RUN, "SecurityHealth"),
                regExpand(LM, K_RUN_OFF, "SecurityHealth", R"(%windir%\system32\SecurityHealthSystray.exe)"),
                reg(LM, R"(SOFTWARE\Policies\Microsoft\Windows Defender Security Center\Notifications)", "DisableNotifications", 1),
            },
            .revert = {
                regExpand(LM, K_RUN, "SecurityHealth", R"(%windir%\system32\SecurityHealthSystray.exe)"),
                regDel(LM, K_RUN_OFF, "SecurityHealth"),
                regDel(LM, R"(SOFTWARE\Policies\Microsoft\Windows Defender Security Center\Notifications)", "DisableNotifications"),
            },
        });
        out.push_back({
            .id = "uac-off", .name = "Turn off UAC",
            .summary = "Admin apps run elevated without a prompt (EnableLUA=0)",
            .details = "Turns off Admin Approval Mode and the consent prompt, as the image does; the PhoenixOS toolkit ships UAC ON/OFF files because the Xbox app cannot sign in without UAC. Takes effect after a restart.",
            .warning = "Every program you start gets full admin rights, and some Store apps (including Xbox sign-in) stop working.",
            .cat = Category::Security, .tier = Tier::Destructive, .src = Source::XLiteImage,
            .flags = F_TOOLKIT | F_REBOOT,
            .apply  = {
                reg(LM, POL_SYSTEM, "EnableLUA", 0),
                reg(LM, POL_SYSTEM, "ConsentPromptBehaviorAdmin", 0),
                reg(LM, POL_SYSTEM, "PromptOnSecureDesktop", 0),
            },
            .revert = {
                reg(LM, POL_SYSTEM, "EnableLUA", 1),
                reg(LM, POL_SYSTEM, "ConsentPromptBehaviorAdmin", 5),
                reg(LM, POL_SYSTEM, "PromptOnSecureDesktop", 1),
            },
        });
        out.push_back({
            .id = "firewall-off", .name = "Turn off Windows Firewall",
            .summary = "Firewall off for all profiles and its warnings silenced",
            .details = "Runs 'netsh advfirewall set allprofiles state off' and turns off Security and Maintenance notifications, exactly like the PhoenixOS FirewallOFF.cmd switch; revert matches FirewallON.cmd. The image itself ships with the firewall on.",
            .warning = "Incoming connections are no longer filtered. Only use this on a trusted, isolated network.",
            .cat = Category::Security, .tier = Tier::Destructive, .src = Source::XLiteToolkit,
            .flags = F_TOOLKIT,
            .apply  = {
                cmd("netsh.exe", "advfirewall set allprofiles state off", "Turn the firewall off for all profiles"),
                reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Notifications\Settings\Windows.SystemToast.SecurityAndMaintenance)", "Enabled", 0),
            },
            .revert = {
                cmd("netsh.exe", "advfirewall set allprofiles state on", "Turn the firewall on for all profiles"),
                regDel(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Notifications\Settings\Windows.SystemToast.SecurityAndMaintenance)", "Enabled"),
            },
            .detect = {
                reg(LM, path(K_FW, "DomainProfile").c_str(), "EnableFirewall", 0),
                reg(LM, path(K_FW, "StandardProfile").c_str(), "EnableFirewall", 0),
                reg(LM, path(K_FW, "PublicProfile").c_str(), "EnableFirewall", 0),
                reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Notifications\Settings\Windows.SystemToast.SecurityAndMaintenance)", "Enabled", 0),
            },
        });
        out.push_back({
            .id = "firewall-prompts", .name = "Silence firewall block prompts",
            .summary = "Blocked apps are blocked quietly, without the allow prompt",
            .details = "Turns off the inbound 'Windows Firewall has blocked some features' notification on all profiles; a new listening app is blocked silently until you add a rule. Set in the image's firewall policy.",
            .cat = Category::Security, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .apply  = { cmd("netsh.exe", "advfirewall set allprofiles settings inboundusernotification disable", "Turn off firewall block notifications") },
            .revert = { cmd("netsh.exe", "advfirewall set allprofiles settings inboundusernotification enable", "Turn on firewall block notifications") },
            .detect = {
                reg(LM, path(K_FW, "DomainProfile").c_str(), "DisableNotifications", 1),
                reg(LM, path(K_FW, "StandardProfile").c_str(), "DisableNotifications", 1),
                reg(LM, path(K_FW, "PublicProfile").c_str(), "DisableNotifications", 1),
            },
        });
        out.push_back({
            .id = "cpu-mitigations", .name = "Turn off Spectre/Meltdown fixes",
            .summary = "Disables CPU speculative-execution mitigations",
            .details = "Sets FeatureSettingsOverride and FeatureSettingsOverrideMask to 3, which turns off the Spectre v2 and Meltdown mitigations and can speed up older Intel CPUs a little. Set in the image's Memory Management key.",
            .warning = "Lets malicious code, including scripts in a browser, read memory it should not. Not advisable on any internet-connected PC.",
            .cat = Category::Security, .tier = Tier::Destructive, .src = Source::XLiteImage,
            .flags = F_REVERT_DELETES | F_REBOOT,
            .apply = {
                reg(LM, K_MM, "FeatureSettingsOverride", 3),
                reg(LM, K_MM, "FeatureSettingsOverrideMask", 3),
            },
        });
        out.push_back({
            .id = "download-warnings", .name = "Turn off download warnings",
            .summary = "Downloads lose Mark of the Web; .exe, .bat and .vbs open without warning",
            .details = "Stops Attachment Manager saving zone information on downloads and marks .exe, .bat, .cmd, .vbs, .msi, .reg and other types as low risk, so SmartScreen and Office Protected View no longer treat downloads as internet files. Set in the image's default and Admin user profiles.",
            .warning = "Removes a key malware defense: downloaded programs and scripts run without the internet-file warning.",
            .cat = Category::Security, .tier = Tier::Destructive, .src = Source::XLiteImage,
            .flags = F_REVERT_DELETES,
            .apply = {
                reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Policies\Attachments)", "SaveZoneInformation", 1),
                regSz(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Policies\Associations)", "LowRiskFileTypes",
                      ".avi;.bat;.com;.cmd;.exe;.htm;.html;.lnk;.mpg;.mpeg;.mov;.mp3;.msi;.m3u;.rar;.reg;.txt;.vbs;.wav;.zip;"),
            },
        });

        // =====================================================================================
        // PERFORMANCE
        // =====================================================================================
        out.push_back({
            .id = "prefetch", .name = "Turn off Prefetch",
            .summary = "Prefetcher and Superfetch disabled",
            .details = "Sets EnablePrefetcher and EnableSuperfetch to 0; boot and app launches can be slower on hard disks. Set in the image's SYSTEM hive; revert restores the stock EnablePrefetcher=3.",
            .cat = Category::Performance, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE, .flags = F_REBOOT,
            .apply  = {
                reg(LM, K_PREFETCH, "EnablePrefetcher", 0),
                reg(LM, K_PREFETCH, "EnableSuperfetch", 0),
            },
            .revert = {
                reg(LM, K_PREFETCH, "EnablePrefetcher", 3),
                regDel(LM, K_PREFETCH, "EnableSuperfetch"),
            },
        });
        out.push_back({
            .id = "paging-exec", .name = "Keep kernel in RAM",
            .summary = "Kernel and drivers are never paged out to disk",
            .details = "Sets DisablePagingExecutive to 1, trading a little RAM for responsiveness after idle. Set in the image's Memory Management key.",
            .cat = Category::Performance, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE, .flags = F_REBOOT,
            .apply  = { reg(LM, K_MM, "DisablePagingExecutive", 1) },
            .revert = { reg(LM, K_MM, "DisablePagingExecutive", 0) },
        });
        out.push_back({
            .id = "fast-ui", .name = "Open menus instantly",
            .summary = "Removes the 400 ms delay before submenus open",
            .details = "Sets MenuShowDelay to 0 for the current user. Set in the image's default and Admin user profiles.",
            .cat = Category::Performance, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE | P_LOOK, .flags = F_SIGNOUT,
            .apply  = { regSz(CU, K_DESKTOP, "MenuShowDelay", "0") },
            .revert = { regSz(CU, K_DESKTOP, "MenuShowDelay", "400") },
        });
        out.push_back({
            .id = "fast-shutdown", .name = "Close hung apps faster",
            .summary = "Shorter hang timeouts; apps are closed automatically at shutdown",
            .details = "Sets AutoEndTasks, HungAppTimeout and WaitToKillAppTimeout (2.5 s) and LowLevelHooksTimeout (1 s) for the current user. Set in the image's default and Admin user profiles.",
            .warning = "Apps with unsaved work are closed at shutdown without asking.",
            .cat = Category::Performance, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE, .flags = F_REVERT_DELETES | F_SIGNOUT,
            .apply = {
                regSz(CU, K_DESKTOP, "AutoEndTasks", "1"),
                regSz(CU, K_DESKTOP, "HungAppTimeout", "2500"),
                regSz(CU, K_DESKTOP, "WaitToKillAppTimeout", "2500"),
                regSz(CU, K_DESKTOP, "LowLevelHooksTimeout", "1000"),
            },
        });
        out.push_back({
            .id = "visualfx", .name = "Trim visual effects",
            .summary = "No window, taskbar or Peek animations",
            .details = "Turns off minimize/maximize and taskbar animations and Aero Peek and marks Performance Options as Custom, matching the image's Admin profile. The image's other effect checkboxes live in the binary UserPreferencesMask, which XO cannot write yet.",
            .cat = Category::Performance, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE | P_LOOK, .flags = F_SIGNOUT | F_EXPLORER,
            .apply = {
                reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\VisualEffects)", "VisualFXSetting", 3),
                regSz(CU, R"(Control Panel\Desktop\WindowMetrics)", "MinAnimate", "0"),
                reg(CU, EXP_ADVANCED, "TaskbarAnimations", 0),
                reg(CU, EXP_ADVANCED, "DisablePreviewDesktop", 1),
                reg(CU, R"(SOFTWARE\Microsoft\Windows\DWM)", "EnableAeroPeek", 0),
            },
            .revert = {
                regDel(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\VisualEffects)", "VisualFXSetting"),
                regSz(CU, R"(Control Panel\Desktop\WindowMetrics)", "MinAnimate", "1"),
                regDel(CU, EXP_ADVANCED, "TaskbarAnimations"),
                regDel(CU, EXP_ADVANCED, "DisablePreviewDesktop"),
                regDel(CU, R"(SOFTWARE\Microsoft\Windows\DWM)", "EnableAeroPeek"),
            },
        });
        out.push_back({
            .id = "startup-delay", .name = "Remove startup app delay",
            .summary = "Startup apps launch right after sign-in",
            .details = "Sets Explorer's StartupDelayInMSec to 0 so startup apps are not held back for several seconds after sign-in. Set in the image's default and Admin user profiles.",
            .cat = Category::Performance, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE, .flags = F_REVERT_DELETES,
            .apply = { reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Serialize)", "StartupDelayInMSec", 0) },
        });
        out.push_back({
            .id = "power-throttle", .name = "Turn off power throttling",
            .summary = "Background apps are not slowed down to save power",
            .details = "Sets PowerThrottlingOff to 1, which raises battery drain on laptops. Set in the image's SYSTEM hive.",
            .cat = Category::Performance, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE, .flags = F_REVERT_DELETES | F_REBOOT,
            .apply = { reg(LM, R"(SYSTEM\CurrentControlSet\Control\Power\PowerThrottling)", "PowerThrottlingOff", 1) },
        });
        out.push_back({
            .id = "gaming-mmcss", .name = "Prioritize games",
            .summary = "Multimedia scheduler favors games and stops throttling the network",
            .details = "Turns off multimedia network throttling, lowers SystemResponsiveness and raises the Games task to High scheduling, CPU priority 6 and High I/O priority. Set in the image's Multimedia SystemProfile; revert restores the stock values.",
            .cat = Category::Performance, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE, .flags = F_REBOOT,
            .apply  = {
                reg(LM, K_MMCSS, "NetworkThrottlingIndex", 0xFFFFFFFFu),
                reg(LM, K_MMCSS, "SystemResponsiveness", 1),
                reg(LM, K_GAMES, "Priority", 6),
                regSz(LM, K_GAMES, "Scheduling Category", "High"),
                regSz(LM, K_GAMES, "SFIO Priority", "High"),
            },
            .revert = {
                reg(LM, K_MMCSS, "NetworkThrottlingIndex", 10),
                reg(LM, K_MMCSS, "SystemResponsiveness", 20),
                reg(LM, K_GAMES, "Priority", 2),
                regSz(LM, K_GAMES, "Scheduling Category", "Medium"),
                regSz(LM, K_GAMES, "SFIO Priority", "Normal"),
            },
        });
        out.push_back({
            .id = "input-preload", .name = "Don't preload the input panel",
            .summary = "Touch keyboard and emoji panel are not preloaded at sign-in",
            .details = "Sets IsInputAppPreloadEnabled to 0 machine-wide and for the current user, saving a little memory; the panels open a bit slower the first time. Set in the image.",
            .cat = Category::Performance, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE, .flags = F_REVERT_DELETES,
            .apply = {
                reg(LM, R"(SOFTWARE\Microsoft\Input)", "IsInputAppPreloadEnabled", 0),
                reg(CU, R"(SOFTWARE\Microsoft\input)", "IsInputAppPreloadEnabled", 0),
            },
        });

        // =====================================================================================
        // SYSTEM
        // =====================================================================================
        out.push_back({
            .id = "xo-high-performance", .name = "Add XO High Performance power plan",
            .summary = "Adds a selectable plan to Windows Power Options",
            .details = "Copies Windows High performance as XO High Performance. Choose it in Control Panel > Power Options. Windows keeps your active plan when XO adds the new one.",
            .warning = "Selecting High Performance can increase power use. Windows limits available plans on Modern Standby devices.",
            .cat = Category::Performance, .tier = Tier::Aggressive, .src = Source::Microsoft,
            .presets = P_PERFORMANCE,
            .apply = { Action{ .op = Op::CreatePerformancePlan } },
        });
        out.push_back({
            .id = "ntfs-8dot3", .name = "Turn off 8.3 short names",
            .summary = "New files on NTFS drives get no DOS 8.3 alias",
            .details = "Sets NtfsDisable8dot3NameCreation to 1 for all volumes, which speeds up file creation in very large folders; a few very old installers need short names. Set in the image (stock is 2, per volume).",
            .cat = Category::System, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE, .flags = F_REBOOT,
            .apply  = { reg(LM, R"(SYSTEM\CurrentControlSet\Control\FileSystem)", "NtfsDisable8dot3NameCreation", 1) },
            .revert = { reg(LM, R"(SYSTEM\CurrentControlSet\Control\FileSystem)", "NtfsDisable8dot3NameCreation", 2) },
        });
        out.push_back({
            .id = "hibernation", .name = "Turn off hibernation",
            .summary = "Deletes hiberfil.sys and turns off Fast Startup",
            .details = "Runs 'powercfg /hibernate off' and clears HiberbootEnabled, matching the image (HibernateEnabled=0, HiberbootEnabled=0). Hibernate and Fast Startup disappear, so cold boots can be slower.",
            .cat = Category::System, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE,
            .apply  = {
                cmd("powercfg.exe", "/hibernate off", "Turn hibernation off and delete hiberfil.sys"),
                reg(LM, R"(SYSTEM\CurrentControlSet\Control\Session Manager\Power)", "HiberbootEnabled", 0),
            },
            .revert = {
                cmd("cmd.exe", "/c powercfg.exe /hibernate on || exit /b 0", "Turn hibernation back on (where the hardware supports it)"),
                reg(LM, R"(SYSTEM\CurrentControlSet\Control\Session Manager\Power)", "HiberbootEnabled", 1),
            },
            .detect = {
                probeHibernate(false),
                reg(LM, R"(SYSTEM\CurrentControlSet\Control\Session Manager\Power)", "HiberbootEnabled", 0),
            },
        });
        out.push_back({
            .id = "crashdump", .name = "Turn off crash dumps",
            .summary = "No memory dump and no event log entry on a blue screen",
            .details = "Sets CrashDumpEnabled and LogEvent to 0, saving disk space but making blue screens very hard to diagnose. Set in the image's CrashControl key; revert restores automatic dumps.",
            .cat = Category::System, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .flags = F_REBOOT,
            .apply  = {
                reg(LM, R"(SYSTEM\CurrentControlSet\Control\CrashControl)", "CrashDumpEnabled", 0),
                reg(LM, R"(SYSTEM\CurrentControlSet\Control\CrashControl)", "LogEvent", 0),
            },
            .revert = {
                reg(LM, R"(SYSTEM\CurrentControlSet\Control\CrashControl)", "CrashDumpEnabled", 7),
                reg(LM, R"(SYSTEM\CurrentControlSet\Control\CrashControl)", "LogEvent", 1),
            },
        });
        out.push_back({
            .id = "pagefile", .name = "Cap the page file at 8 GB",
            .summary = "Page file fixed at 16 MB to 8 GB on C:, swapfile.sys turned off",
            .details = "Replaces the system-managed page file with c:\\pagefile.sys sized 16-8192 MB and sets SwapfileControl to 0, so Store apps get no swapfile.sys. Set in the image's Memory Management key; revert restores the system-managed page file.",
            .warning = "Memory-hungry workloads can run out of memory and crash.",
            .cat = Category::System, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .flags = F_REBOOT,
            .apply  = {
                regMulti(LM, K_MM, "PagingFiles", { R"(c:\pagefile.sys 16 8192)" }),
                reg(LM, K_MM, "SwapfileControl", 0),
            },
            .revert = {
                regMulti(LM, K_MM, "PagingFiles", { R"(?:\pagefile.sys)" }),
                regDel(LM, K_MM, "SwapfileControl"),
            },
        });
        out.push_back({
            .id = "compactos", .name = "Compress Windows (CompactOS)",
            .summary = "Stores Windows system files compressed to save 2-4 GB",
            .details = "Runs 'compact /CompactOS:always', Microsoft's supported way to keep OS files compressed, at a small CPU cost on reads. The Optimum 11 V3 setup uses XPRESS8K on Windows and Program Files. CompactOS is the built-in alternative for Windows system files.",
            .cat = Category::System, .tier = Tier::Aggressive, .src = Source::Microsoft,
            .flags = F_SLOW,
            .apply  = { cmd("compact.exe", "/CompactOS:always", "Compress Windows system files (CompactOS)") },
            .revert = { cmd("compact.exe", "/CompactOS:never", "Decompress Windows system files") },
            .detect = {
                probeWof(R"(%SystemRoot%\regedit.exe)"),
                probeWof(R"(%SystemRoot%\System32\notepad.exe)"),
                probeWof(R"(%SystemRoot%\System32\msinfo32.exe)"),
            },
        });
        out.push_back({
            .id = "compress-drive", .name = "Compress the whole C: drive",
            .summary = "XPRESS8K-compresses every file on the system drive",
            .details = "Runs X-Lite's first-boot command 'compact /c /s /i /a /exe:XPRESS8K' over the whole system drive, compressing programs, user files and Windows alike; files rewritten later are stored uncompressed again. Revert decompresses everything, which needs the space back.",
            .warning = "Takes 10-60 minutes and adds CPU work to every read of a compressed file. Switching it off decompresses everything, which also undoes CompactOS.",
            .cat = Category::System, .tier = Tier::Destructive, .src = Source::XLiteSetup,
            .flags = F_SLOW,
            .apply  = { cmd("compact.exe", R"(/c /s /i /a /exe:XPRESS8K "%SystemDrive%\*")", "XPRESS8K-compress every file on the system drive") },
            .revert = { cmd("compact.exe", R"(/u /s /i /a /exe "%SystemDrive%\*")", "Decompress every file on the system drive") },
            .detect = {
                probeWof(R"(%SystemRoot%\regedit.exe)"),
                probeWof(R"(%SystemRoot%\System32\notepad.exe)"),
                probeWof(R"(%SystemRoot%\System32\msinfo32.exe)"),
                probeWof(R"(%SystemDrive%\Users\Default\NTUSER.DAT)"),   // outside the CompactOS set: tells the two apart
            },
        });
        out.push_back({
            .id = "setup-leftovers", .name = "Delete setup leftovers",
            .summary = "Removes $WINDOWS.~BT, $WINDOWS.~LS and winpepge.sys",
            .details = "Deletes the upgrade staging folders and the WinPE leftover from the system drive, as SetupComplete.cmd does. SetupComplete.cmd also deletes defaultuser0 and system.sav, which XO skips because OEM recovery tools use system.sav.",
            .warning = "After a recent feature update this removes the option to go back to the previous version of Windows.",
            .cat = Category::System, .tier = Tier::Destructive, .src = Source::XLiteSetup,
            .apply  = {
                // "if exist" keeps the exit code 0 when there is nothing to delete (the engine fails on non-zero).
                cmd("cmd.exe", R"X(/c if exist "%SystemDrive%\$WINDOWS.~BT" rd /s /q "%SystemDrive%\$WINDOWS.~BT")X", "Delete the $WINDOWS.~BT upgrade staging folder"),
                cmd("cmd.exe", R"X(/c if exist "%SystemDrive%\$WINDOWS.~LS" rd /s /q "%SystemDrive%\$WINDOWS.~LS")X", "Delete the $WINDOWS.~LS folder"),
                cmd("cmd.exe", R"X(/c if exist "%SystemDrive%\winpepge.sys" (attrib -s -h "%SystemDrive%\winpepge.sys" & del /f /q "%SystemDrive%\winpepge.sys"))X", "Delete the WinPE leftover winpepge.sys"),
            },
            .detect = {
                probeAbsent(R"(%SystemDrive%\$WINDOWS.~BT)"),
                probeAbsent(R"(%SystemDrive%\$WINDOWS.~LS)"),
                probeAbsent(R"(%SystemDrive%\winpepge.sys)"),
            },
        });
        out.push_back({
            .id = "linked-conn", .name = "Show mapped drives to admin apps",
            .summary = "Network drives you map are also visible to elevated programs",
            .details = "Sets EnableLinkedConnections so drives mapped in your normal session also appear in elevated (admin) apps. Set in the image's Policies\\System key.",
            .cat = Category::System, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .flags = F_REVERT_DELETES | F_REBOOT,
            .apply = { reg(LM, POL_SYSTEM, "EnableLinkedConnections", 1) },
        });

        // =====================================================================================
        // INTERFACE
        // =====================================================================================
        Tweak console{
            .id = "xlite-console", .name = "Use the X-Lite console palette",
            .summary = "Blue text, near-black background and bold Consolas for classic consoles",
            .details = "Uses the palette, font and opacity from both profiles of Optimum 11 V3. Open a new Windows Console Host window to see it. Windows Terminal and console shortcuts can use their own settings.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_REVERT_DELETES,
            .apply = {
                reg(CU, "Console", "ScreenColors", 3),
                reg(CU, "Console", "PopupColors", 14),
                reg(CU, "Console", "WindowAlpha", 230),
                regSz(CU, "Console", "FaceName", "Consolas"),
                reg(CU, "Console", "FontFamily", 54),
                reg(CU, "Console", "FontSize", 917504),
                reg(CU, "Console", "FontWeight", 700),
            },
        };
        constexpr uint32_t consoleColors[] = {
            789516, 14300928, 958739, 14521914, 2035653, 9967496, 40129, 13421772,
            7763574, 16742459, 837142, 14079585, 5654759, 10354868, 10875385, 15921906,
        };
        for (int i = 0; i < 16; i++)
        {
            std::string value = i < 10 ? "ColorTable0" : "ColorTable";
            value += std::to_string(i);
            console.apply.push_back(reg(CU, "Console", value.c_str(), consoleColors[i]));
        }
        out.push_back(std::move(console));

        out.push_back({
            .id = "startup-sound", .name = "Turn off startup sound",
            .summary = "No sound when Windows starts",
            .details = "Sets the DisableStartupSound policy. Set in the image's Policies\\System key.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_REVERT_DELETES,
            .apply = { reg(LM, POL_SYSTEM, "DisableStartupSound", 1) },
        });
        out.push_back({
            .id = "dark-mode", .name = "Use dark mode",
            .summary = "Dark theme for apps and for Windows",
            .details = "Sets AppsUseLightTheme and SystemUsesLightTheme to 0 for the current user, the look of the image's Admin profile.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK,
            .apply  = {
                reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Themes\Personalize)", "AppsUseLightTheme", 0),
                reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Themes\Personalize)", "SystemUsesLightTheme", 0),
            },
            .revert = {
                reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Themes\Personalize)", "AppsUseLightTheme", 1),
                reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Themes\Personalize)", "SystemUsesLightTheme", 1),
            },
        });
        out.push_back({
            .id = "taskbar-left", .name = "Align taskbar to the left",
            .summary = "Taskbar icons and Start start at the left edge",
            .details = "Sets TaskbarAl to 0 to move Start and the taskbar buttons left on the native Windows 11 taskbar. The image uses a separate StartAllBack taskbar.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::Microsoft,
            .flags = F_REVERT_DELETES | F_EXPLORER | F_WIN11, .minBuild = 22000,
            .apply = { reg(CU, EXP_ADVANCED, "TaskbarAl", 0) },
        });
        out.push_back({
            .id = "xlite-transparency", .name = "Enable Windows transparency",
            .summary = "Allow translucent shell surfaces where Windows and StartAllBack support them",
            .details = "Uses the transparency setting from the X-Lite 22H2 reference desktop.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_REVERT_DELETES | F_EXPLORER,
            .apply = { reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Themes\Personalize)", "EnableTransparency", 1) },
        });
        out.push_back({
            .id = "xlite-dwm-effects", .name = "Enable X-Lite window effects",
            .summary = "Restore rounded windows and translucent menus where the compositor suppresses them",
            .details = "Applies the Desktop Window Manager override from X-Lite Optimum 11 22H2. In the reference QEMU setup it restores rounded corners and acrylic on StartAllBack menus. This is a system-wide Windows 11 setting and takes effect after restart.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_REVERT_DELETES | F_REBOOT | F_WIN11, .minBuild = 22000,
            .apply = { reg(LM, R"(SOFTWARE\Microsoft\Windows\Dwm)", "ForceEffectMode", 2) },
        });
        out.push_back({
            .id = "clock-sec", .name = "Show seconds in the clock",
            .summary = "Taskbar clock shows seconds",
            .details = "Sets ShowSecondsInSystemClock for the current user; it uses slightly more power. Set in the image's default and Admin user profiles.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_REVERT_DELETES | F_EXPLORER,
            .apply = { reg(CU, EXP_ADVANCED, "ShowSecondsInSystemClock", 1) },
        });
        out.push_back({
            .id = "taskbar-btns", .name = "Hide Task View button",
            .summary = "Removes the Task View button from the taskbar",
            .details = "Sets ShowTaskViewButton to 0, as in the image's default and Admin profiles. Win+Tab still opens Task View.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_REVERT_DELETES | F_EXPLORER,
            .apply = { reg(CU, EXP_ADVANCED, "ShowTaskViewButton", 0) },
        });
        out.push_back({
            .id = "taskbar-chat-off", .name = "Hide the legacy Chat button",
            .summary = "Hides the built-in Chat button on Windows 11 21H2 and 22H2",
            .details = "Sets TaskbarMn to 0, as in both user profiles of the 22621.1992 image. Newer Windows releases use a separate Teams app.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_REVERT_DELETES | F_EXPLORER | F_WIN11, .minBuild = 22000, .maxBuild = 22621,
            .apply = { reg(CU, EXP_ADVANCED, "TaskbarMn", 0) },
        });
        out.push_back({
            .id = "taskbar-cortana-off", .name = "Hide the Cortana taskbar button",
            .summary = "Hides the Cortana shortcut in the Windows 10 taskbar",
            .details = "Sets ShowCortanaButton to 0 for the current user, matching both profiles in the reference image. Taskbar Search stays available.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_REVERT_DELETES | F_EXPLORER, .minBuild = 19041, .maxBuild = 19045,
            .apply = { reg(CU, EXP_ADVANCED, "ShowCortanaButton", 0) },
        });
        out.push_back({
            .id = "taskbar-quiet", .name = "Stop taskbar badges and flashing",
            .summary = "No unread-count badges and no flashing taskbar buttons",
            .details = "Sets TaskbarBadges and TaskbarFlashing to 0, plus TaskbarSn as found alongside them, as in the image's Admin profile.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_REVERT_DELETES | F_EXPLORER | F_WIN11, .minBuild = 22000,
            .apply = {
                reg(CU, EXP_ADVANCED, "TaskbarBadges", 0),
                reg(CU, EXP_ADVANCED, "TaskbarFlashing", 0),
                reg(CU, EXP_ADVANCED, "TaskbarSn", 0),
            },
        });
        out.push_back({
            .id = "searchbox", .name = "Hide taskbar search box",
            .summary = "Removes the search box and icon from the taskbar",
            .details = "Sets SearchboxTaskbarMode to 0; press Win or Win+S to search. Set in the image's default and Admin user profiles.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_REVERT_DELETES | F_EXPLORER,
            .apply = { reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Search)", "SearchboxTaskbarMode", 0) },
        });
        out.push_back({
            .id = "snap-off", .name = "Turn off Snap layouts flyout",
            .summary = "No layout grid when you hover over the maximize button",
            .details = "Sets EnableSnapAssistFlyout to 0; Win+Z and dragging windows to screen edges still work. Off in the image, and the PhoenixOS toolkit has Snap Layouts ON/OFF files.",
            .cat = Category::Interface, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_TOOLKIT | F_REVERT_DELETES | F_WIN11, .minBuild = 22000,
            .apply = { reg(CU, EXP_ADVANCED, "EnableSnapAssistFlyout", 0) },
        });
        out.push_back({
            .id = "snap-bar", .name = "Turn off Snap bar",
            .summary = "No layout bar when you drag a window to the top of the screen",
            .details = "Sets EnableSnapBar to 0. Off in the image, and the PhoenixOS toolkit has Snap Bar ON/OFF files.",
            .cat = Category::Interface, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_TOOLKIT | F_REVERT_DELETES | F_WIN11, .minBuild = 22000,
            .apply = { reg(CU, EXP_ADVANCED, "EnableSnapBar", 0) },
        });
        out.push_back({
            .id = "widgets-off", .name = "Turn off Widgets",
            .summary = "Widgets board and taskbar news feed disabled by policy",
            .details = "Sets the AllowNewsAndInterests policy to 0, as the image does; the PhoenixOS toolkit has Widgets ON/OFF files. The image also removes the Widgets app (see Remove bundled consumer apps).",
            .cat = Category::Interface, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .presets = P_PRIVACY | P_LOOK, .flags = F_TOOLKIT | F_REVERT_DELETES | F_WIN11, .minBuild = 22000,
            .apply = { reg(LM, R"(SOFTWARE\Policies\Microsoft\Dsh)", "AllowNewsAndInterests", 0) },
        });
        out.push_back({
            .id = "ink-off", .name = "Turn off Windows Ink Workspace",
            .summary = "Pen menu and Ink Workspace disabled by policy",
            .details = "Sets AllowWindowsInkWorkspace to 0, as the image does; the PhoenixOS toolkit ships an Ink Workspace enabler. Only matters on devices with a pen.",
            .cat = Category::Interface, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .flags = F_TOOLKIT | F_REVERT_DELETES,
            .apply = { reg(LM, R"(SOFTWARE\Policies\Microsoft\WindowsInkWorkspace)", "AllowWindowsInkWorkspace", 0) },
        });
        out.push_back({
            .id = "gamebar", .name = "Turn off Game Bar prompts",
            .summary = "No controller shortcut, startup tips or Game Mode pop-ups",
            .details = "Turns off opening Game Bar from a controller, the Game Bar startup panel and Game Mode notifications; Game Mode itself stays on. Set in the image's default and Admin user profiles.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .flags = F_REVERT_DELETES,
            .apply = {
                reg(CU, R"(SOFTWARE\Microsoft\GameBar)", "UseNexusForGameBarEnabled", 0),
                reg(CU, R"(SOFTWARE\Microsoft\GameBar)", "GamepadNexusChordEnabled", 0),
                reg(CU, R"(SOFTWARE\Microsoft\GameBar)", "ShowStartupPanel", 0),
                reg(CU, R"(SOFTWARE\Microsoft\GameBar)", "ShowGameModeNotifications", 0),
            },
        });
        out.push_back({
            .id = "no-recommend", .name = "Hide Start recommendations",
            .summary = "Turns off the Start menu Recommended feed for this user",
            .details = "Sets ShowRecommendations to 0 under Explorer for the current user, as in the image's Admin profile. How much of the Recommended section it hides varies by build; the app-tracking and suggestions tweaks cover the rest.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_REVERT_DELETES | F_EXPLORER | F_WIN11, .minBuild = 22000,
            .apply = { reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer)", "ShowRecommendations", 0) },
        });
        out.push_back({
            .id = "black-logon", .name = "Turn off sign-in screen blur",
            .summary = "Sign-in screen shows its background without the acrylic blur",
            .details = "Sets the DisableAcrylicBackgroundOnLogon policy, as the image does. The image's black Winlogon Background value is the Windows default, so XO leaves it alone.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_REVERT_DELETES,
            .apply = { reg(LM, K_POL_WINSYS, "DisableAcrylicBackgroundOnLogon", 1) },
        });
        out.push_back({
            .id = "hide-settings", .name = "Hide Maps and holographic pages",
            .summary = "Removes the Maps and Holographic audio pages from Settings",
            .details = "Sets SettingsPageVisibility to hide:maps;holographic-audio, as the image does (it also removes the Maps app). Replaces any SettingsPageVisibility value already set.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_REVERT_DELETES,
            .apply = { regSz(LM, POL_EXPLORER, "SettingsPageVisibility", "hide:maps;holographic-audio") },
        });
        out.push_back({
            .id = "jpeg-quality", .name = "Keep wallpaper at full quality",
            .summary = "Stops Windows recompressing JPEG wallpapers",
            .details = "Sets JPEGImportQuality to 99 so wallpapers are not re-encoded at 85% quality. Set in the image's default and Admin user profiles.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_REVERT_DELETES,
            .apply = { reg(CU, K_DESKTOP, "JPEGImportQuality", 99) },
        });
        out.push_back({
            .id = "prtscn-clipboard", .name = "Restore classic Print Screen",
            .summary = "Print Screen copies the screen instead of opening Snipping Tool",
            .details = "Sets PrintScreenKeyForSnippingEnabled to 0 for the current user. Set in the image, which also removes Snipping Tool.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .flags = F_REVERT_DELETES | F_SIGNOUT,
            .apply = { reg(CU, R"(Control Panel\Keyboard)", "PrintScreenKeyForSnippingEnabled", 0) },
        });
        out.push_back({
            .id = "keyboard-repeat", .name = "Shorten key repeat delay",
            .summary = "Held keys start repeating sooner",
            .details = "Sets KeyboardDelay to 0, the shortest delay, for the current user; the repeat rate is already at its fastest by default. Set in the image's default and Admin user profiles.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE, .flags = F_SIGNOUT,
            .apply  = { regSz(CU, R"(Control Panel\Keyboard)", "KeyboardDelay", "0") },
            .revert = { regSz(CU, R"(Control Panel\Keyboard)", "KeyboardDelay", "1") },
        });
        out.push_back({
            .id = "dynamic-lighting", .name = "Turn off Dynamic Lighting",
            .summary = "Windows stops controlling RGB lighting devices",
            .details = "Sets AmbientLightingEnabled to 0 for the current user, leaving RGB keyboards, mice and light strips to their own software. Set in the image's default profile.",
            .cat = Category::Interface, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE, .flags = F_REVERT_DELETES,
            .apply = { reg(CU, R"(SOFTWARE\Microsoft\Lighting)", "AmbientLightingEnabled", 0) },
        });
        out.push_back({
            .id = "cpanel-icons", .name = "Open Control Panel in icon view",
            .summary = "Control Panel lists all items as icons",
            .details = "Sets AllItemsIconView and StartupPage to 1 for the current user. Set in the image's default profile.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_REVERT_DELETES,
            .apply = {
                reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\ControlPanel)", "AllItemsIconView", 1),
                reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\ControlPanel)", "StartupPage", 1),
            },
        });

        // =====================================================================================
        // FILE EXPLORER
        // =====================================================================================
        out.push_back({
            .id = "sync-notifs", .name = "Hide sync provider ads",
            .summary = "No OneDrive and Microsoft 365 promotions in File Explorer",
            .details = "Sets ShowSyncProviderNotifications to 0. Set in the image's default and Admin user profiles.",
            .cat = Category::Explorer, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES | F_EXPLORER,
            .apply = { reg(CU, EXP_ADVANCED, "ShowSyncProviderNotifications", 0) },
        });
        out.push_back({
            .id = "fileext", .name = "Show file extensions",
            .summary = "File Explorer always shows extensions such as .exe and .pdf",
            .details = "Sets HideFileExt to 0, which also makes disguised files such as invoice.pdf.exe easy to spot. Set in the image's default and Admin user profiles.",
            .cat = Category::Explorer, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_EXPLORER,
            .apply  = { reg(CU, EXP_ADVANCED, "HideFileExt", 0) },
            .revert = { reg(CU, EXP_ADVANCED, "HideFileExt", 1) },
        });
        out.push_back({
            .id = "hidden-files", .name = "Show hidden files",
            .summary = "File Explorer shows hidden files and folders",
            .details = "Sets Hidden to 1; protected operating system files stay hidden. Set in the image's default and Admin user profiles.",
            .cat = Category::Explorer, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_EXPLORER,
            .apply  = { reg(CU, EXP_ADVANCED, "Hidden", 1) },
            .revert = { reg(CU, EXP_ADVANCED, "Hidden", 2) },
        });
        out.push_back({
            .id = "this-pc", .name = "Open File Explorer to This PC",
            .summary = "File Explorer starts on This PC instead of Home",
            .details = "Sets LaunchTo to 1. Set in the image's default and Admin user profiles.",
            .cat = Category::Explorer, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_REVERT_DELETES,
            .apply = { reg(CU, EXP_ADVANCED, "LaunchTo", 1) },
        });
        out.push_back({
            .id = "compact-mode", .name = "Use compact File Explorer",
            .summary = "Tighter spacing between items in File Explorer",
            .details = "Sets UseCompactMode to 1. Set in the image's default and Admin user profiles.",
            .cat = Category::Explorer, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_REVERT_DELETES | F_EXPLORER | F_WIN11, .minBuild = 22000,
            .apply = { reg(CU, EXP_ADVANCED, "UseCompactMode", 1) },
        });
        out.push_back({
            .id = "explorer-details", .name = "Show extra Explorer details",
            .summary = "Compressed files in color; copy dialog opens in detailed view",
            .details = "Sets ShowCompColor (NTFS-compressed files shown in blue) and EnthusiastMode (the file copy dialog opens with More details). ShowCompColor comes from the image's Admin profile, EnthusiastMode from its default profile.",
            .cat = Category::Explorer, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_REVERT_DELETES | F_EXPLORER,
            .apply = {
                reg(CU, EXP_ADVANCED, "ShowCompColor", 1),
                reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\OperationStatusManager)", "EnthusiastMode", 1),
            },
        });
        out.push_back({
            .id = "shortcut-resolve", .name = "Don't search for shortcut targets",
            .summary = "Broken shortcuts fail fast instead of searching your drives",
            .details = "Sets the NoResolveSearch, NoResolveTrack and LinkResolveIgnoreLinkInfo policies, so Windows does not scan drives or use link tracking to find a moved shortcut target. Set in the image's Explorer policies.",
            .cat = Category::Explorer, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE, .flags = F_REVERT_DELETES,
            .apply = {
                reg(LM, POL_EXPLORER, "NoResolveSearch", 1),
                reg(LM, POL_EXPLORER, "NoResolveTrack", 1),
                reg(LM, POL_EXPLORER, "LinkResolveIgnoreLinkInfo", 1),
            },
        });
        out.push_back({
            .id = "low-disk-warn", .name = "Hide low disk space warnings",
            .summary = "No notification when a drive is nearly full",
            .details = "Sets the NoLowDiskSpaceChecks policy, so you are not warned when a drive is almost full. Set in the image's Explorer policies.",
            .cat = Category::Explorer, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .flags = F_REVERT_DELETES,
            .apply = { reg(LM, POL_EXPLORER, "NoLowDiskSpaceChecks", 1) },
        });
        out.push_back({
            .id = "no-openwith-store", .name = "Stop Store lookups in Open with",
            .summary = "Unknown file types do not offer a Store or web search",
            .details = "Sets the NoUseStoreOpenWith and NoInternetOpenWith policies, so the Open with dialog lists only installed apps. Set in the image's HKLM policies.",
            .cat = Category::Explorer, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK, .flags = F_REVERT_DELETES,
            .apply = {
                reg(LM, R"(SOFTWARE\Policies\Microsoft\Windows\Explorer)", "NoUseStoreOpenWith", 1),
                reg(LM, POL_EXPLORER, "NoInternetOpenWith", 1),
            },
        });

        // =====================================================================================
        // CONTEXT MENUS (desktop background and folders; under Show more options on Windows 11)
        // =====================================================================================
        out.push_back({
            .id = "ctx-kill", .name = "Add Kill Unresponsive Tasks",
            .summary = "Desktop right-click item that ends every hung program",
            .details = "Adds a desktop menu item that runs taskkill on every Not Responding process. Verbatim from the image.",
            .cat = Category::ContextMenu, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK,
            .apply = {
                regSz(LM, path(K_DBG, "KillNRTasks").c_str(), "icon", "taskmgr.exe,-30651"),
                regSz(LM, path(K_DBG, "KillNRTasks").c_str(), "MUIverb", "Kill Unresponsive Tasks"),
                regSz(LM, path(K_DBG, R"(KillNRTasks\command)").c_str(), "", R"(CMD.exe /C taskkill.exe /f /fi "status eq Not Responding" & Pause)"),
            },
            .revert = { regDelKey(LM, path(K_DBG, "KillNRTasks").c_str()) },
        });
        out.push_back({
            .id = "ctx-rexplorer", .name = "Add Restart Explorer menu",
            .summary = "Desktop submenu to restart Explorer now or after a pause",
            .details = "Adds a Restart Explorer submenu with Restart Explorer Now and Restart Explorer with Pause. Verbatim from the image.",
            .cat = Category::ContextMenu, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK,
            .apply = {
                regSz(LM, path(K_DBG, "Restart Explorer").c_str(), "icon", "explorer.exe"),
                regSz(LM, path(K_DBG, "Restart Explorer").c_str(), "SubCommands", ""),
                regSz(LM, path(K_DBG, R"(Restart Explorer\shell\01menu)").c_str(), "MUIVerb", "Restart Explorer Now"),
                regExpand(LM, path(K_DBG, R"(Restart Explorer\shell\01menu\command)").c_str(), "",
                          "cmd.exe /c taskkill /f /im explorer.exe  & start explorer.exe"),
                regSz(LM, path(K_DBG, R"(Restart Explorer\shell\02menu)").c_str(), "MUIVerb", "Restart Explorer with Pause"),
                reg(LM, path(K_DBG, R"(Restart Explorer\shell\02menu)").c_str(), "CommandFlags", 32),
                regExpand(LM, path(K_DBG, R"(Restart Explorer\shell\02menu\command)").c_str(), "",
                          "cmd.exe /c @echo off & echo. & echo Stopping explorer.exe process . . . & echo. & taskkill /f /im explorer.exe & echo. & echo. & echo Waiting to start explorer.exe process when you are ready . . . & pause && start explorer.exe && exit"),
            },
            .revert = { regDelKey(LM, path(K_DBG, "Restart Explorer").c_str()) },
        });
        out.push_back({
            .id = "ctx-safemode", .name = "Add Safe Mode menu",
            .summary = "Desktop submenu to restart into Safe Mode variants or normal mode",
            .details = "Adds four elevated entries (normal, Safe Mode, Safe Mode with Networking, Safe Mode with Command Prompt) that set the boot mode with bcdedit and restart at once. Verbatim from the image, including the command-prompt entry the old catalog missed.",
            .cat = Category::ContextMenu, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK,
            .apply = {
                regSz(LM, path(K_DBG, "SafeMode").c_str(), "icon", "bootux.dll,-1032"),
                regSz(LM, path(K_DBG, "SafeMode").c_str(), "MUIVerb", "Safe Mode"),
                regSz(LM, path(K_DBG, "SafeMode").c_str(), "SubCommands", ""),
                regSz(LM, path(K_DBG, R"(SafeMode\shell\001-NormalMode)").c_str(), "", "Restart in Normal Mode"),
                regSz(LM, path(K_DBG, R"(SafeMode\shell\001-NormalMode)").c_str(), "HasLUAShield", ""),
                regSz(LM, path(K_DBG, R"(SafeMode\shell\001-NormalMode\command)").c_str(), "",
                      R"X(powershell -windowstyle hidden -command "Start-Process cmd -ArgumentList '/s,/c,bcdedit /deletevalue {current} safeboot & bcdedit /deletevalue {current} safebootalternateshell & shutdown -r -t 00 -f' -Verb runAs")X"),
                regSz(LM, path(K_DBG, R"(SafeMode\shell\002-SafeMode)").c_str(), "", "Restart in Safe Mode"),
                regSz(LM, path(K_DBG, R"(SafeMode\shell\002-SafeMode)").c_str(), "HasLUAShield", ""),
                regSz(LM, path(K_DBG, R"(SafeMode\shell\002-SafeMode\command)").c_str(), "",
                      R"X(powershell -windowstyle hidden -command "Start-Process cmd -ArgumentList '/s,/c,bcdedit /set {current} safeboot minimal & bcdedit /deletevalue {current} safebootalternateshell & shutdown -r -t 00 -f' -Verb runAs")X"),
                regSz(LM, path(K_DBG, R"(SafeMode\shell\003-SafeModeNetworking)").c_str(), "", "Restart in Safe Mode with Networking"),
                regSz(LM, path(K_DBG, R"(SafeMode\shell\003-SafeModeNetworking)").c_str(), "HasLUAShield", ""),
                regSz(LM, path(K_DBG, R"(SafeMode\shell\003-SafeModeNetworking\command)").c_str(), "",
                      R"X(powershell -windowstyle hidden -command "Start-Process cmd -ArgumentList '/s,/c,bcdedit /set {current} safeboot network & bcdedit /deletevalue {current} safebootalternateshell & shutdown -r -t 00 -f' -Verb runAs")X"),
                regSz(LM, path(K_DBG, R"(SafeMode\shell\004-SafeModeCommandPrompt)").c_str(), "", "Restart in Safe Mode with Command Prompt"),
                regSz(LM, path(K_DBG, R"(SafeMode\shell\004-SafeModeCommandPrompt)").c_str(), "HasLUAShield", ""),
                regSz(LM, path(K_DBG, R"(SafeMode\shell\004-SafeModeCommandPrompt\command)").c_str(), "",
                      R"X(powershell -windowstyle hidden -command "Start-Process cmd -ArgumentList '/s,/c,bcdedit /set {current} safeboot minimal & bcdedit /set {current} safebootalternateshell yes & shutdown -r -t 00 -f' -Verb runAs")X"),
            },
            .revert = { regDelKey(LM, path(K_DBG, "SafeMode").c_str()) },
        });
        out.push_back({
            .id = "ctx-sysprops", .name = "Add System Properties item",
            .summary = "Desktop right-click opens Advanced System Properties",
            .details = "Adds a desktop menu item that runs SystemPropertiesAdvanced.exe. Verbatim from the image.",
            .cat = Category::ContextMenu, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK,
            .apply = {
                regSz(LM, path(K_DBG, "System Properties").c_str(), "icon", "SystemPropertiesAdvanced.exe"),
                regSz(LM, path(K_DBG, "System Properties").c_str(), "MUIverb", "System Properties"),
                regSz(LM, path(K_DBG, R"(System Properties\command)").c_str(), "", "SystemPropertiesAdvanced.exe"),
            },
            .revert = { regDelKey(LM, path(K_DBG, "System Properties").c_str()) },
        });
        out.push_back({
            .id = "ctx-controlpanel", .name = "Add Control Panel menu",
            .summary = "Desktop submenu for Control Panel, all items and God Mode",
            .details = "Adds a Control Panel submenu that opens the category view, the all-items icon view and All Tasks (God Mode). Verbatim from the image; the recon report and old catalog missed it.",
            .cat = Category::ContextMenu, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .presets = P_LOOK,
            .apply = {
                regSz(LM, path(K_DBG, "ControlPanel").c_str(), "MUIVerb", "Control Panel"),
                regSz(LM, path(K_DBG, "ControlPanel").c_str(), "SubCommands", ""),
                regSz(LM, path(K_DBG, "ControlPanel").c_str(), "Icon", "imageres.dll,-27"),
                regSz(LM, path(K_DBG, R"(ControlPanel\shell\001flyout)").c_str(), "", "Control Panel (Category)"),
                regSz(LM, path(K_DBG, R"(ControlPanel\shell\001flyout)").c_str(), "Icon", "imageres.dll,-27"),
                regSz(LM, path(K_DBG, R"(ControlPanel\shell\001flyout\command)").c_str(), "", "explorer.exe shell:::{26EE0668-A00A-44D7-9371-BEB064C98683}"),
                regSz(LM, path(K_DBG, R"(ControlPanel\shell\002flyout)").c_str(), "", "All Control Panel Items (Icons)"),
                regSz(LM, path(K_DBG, R"(ControlPanel\shell\002flyout)").c_str(), "Icon", "imageres.dll,-27"),
                regSz(LM, path(K_DBG, R"(ControlPanel\shell\002flyout\command)").c_str(), "", "explorer.exe shell:::{21EC2020-3AEA-1069-A2DD-08002B30309D}"),
                regSz(LM, path(K_DBG, R"(ControlPanel\shell\003flyout)").c_str(), "", "All Tasks (God Mode)"),
                regSz(LM, path(K_DBG, R"(ControlPanel\shell\003flyout)").c_str(), "Icon", "imageres.dll,-27"),
                regSz(LM, path(K_DBG, R"(ControlPanel\shell\003flyout\command)").c_str(), "", "explorer.exe shell:::{ED7BA470-8E54-465E-825C-99712043E01C}"),
            },
            .revert = { regDelKey(LM, path(K_DBG, "ControlPanel").c_str()) },
        });
        {
            // "Command Prompt" cascade: identical on four shell roots; drives and folders pass %L, backgrounds %V.
            struct Root { const char* key; const char* arg; };
            const Root roots[] = {
                { R"(SOFTWARE\Classes\DesktopBackground\Shell\CommandPrompt)", "%V" },
                { R"(SOFTWARE\Classes\Directory\Background\shell\CommandPrompt)", "%V" },
                { R"(SOFTWARE\Classes\Directory\shell\CommandPrompt)", "%L" },
                { R"(SOFTWARE\Classes\Drive\shell\CommandPrompt)", "%L" },
            };
            std::vector<Action> apply, revert;
            for (const Root& r : roots)
            {
                const std::string k = r.key;
                const std::string elevated = std::string(R"X(cmd /c echo|set/p=")X") + r.arg +
                    R"X("|powershell -NoP -W 1 -NonI -NoL "SaPs 'cmd' -Args '/c """cd /d',$([char]34+$Input+[char]34),'^&^& start /b cmd.exe"""' -Verb RunAs")X";
                apply.push_back(regSz(LM, k.c_str(), "Icon", "imageres.dll,-5323"));
                apply.push_back(regSz(LM, k.c_str(), "MUIVerb", "Command Prompt"));
                apply.push_back(regSz(LM, k.c_str(), "SubCommands", ""));
                apply.push_back(regSz(LM, (k + R"(\shell\cmd1)").c_str(), "", "@shell32.dll,-8506"));
                apply.push_back(regSz(LM, (k + R"(\shell\cmd1)").c_str(), "MUIVerb", "Open here"));
                apply.push_back(regSz(LM, (k + R"(\shell\cmd1)").c_str(), "Icon", "imageres.dll,-5323"));
                apply.push_back(regSz(LM, (k + R"(\shell\cmd1)").c_str(), "NoWorkingDirectory", ""));
                const std::string command = std::string(R"(conhost.exe cmd.exe /s /k pushd ")") + r.arg + '"';
                apply.push_back(regSz(LM, (k + R"(\shell\cmd1\command)").c_str(), "", command.c_str()));
                apply.push_back(regSz(LM, (k + R"(\shell\cmd2)").c_str(), "", "Open here as administrator"));
                apply.push_back(regSz(LM, (k + R"(\shell\cmd2)").c_str(), "HasLUAShield", ""));
                apply.push_back(regSz(LM, (k + R"(\shell\cmd2)").c_str(), "Icon", "imageres.dll,-5324"));
                apply.push_back(regSz(LM, (k + R"(\shell\cmd2\command)").c_str(), "", elevated.c_str()));
                revert.push_back(regDelKey(LM, k.c_str()));
            }
            out.push_back({
                .id = "ctx-cmd", .name = "Add Command Prompt menu",
                .summary = "Open cmd here, normally or as admin, from folders, drives and desktop",
                .details = "Adds the Command Prompt submenu from the image to folders, folder backgrounds, drives and the desktop. Open here uses Windows Console Host so the X-Lite console settings apply.",
                .cat = Category::ContextMenu, .tier = Tier::Recommended, .src = Source::XLiteImage,
                .presets = P_LOOK,
                .apply = std::move(apply),
                .revert = std::move(revert),
            });
        }
        {
            std::vector<Action> apply, revert;
            // Explorer supplies the working directory. Keeping it out of the command text also
            // lets paths containing PowerShell syntax pass through unchanged.
            for (const char* key : {
                 R"(SOFTWARE\Classes\Directory\Background\shell\PowerShellAsAdmin)",
                 R"(SOFTWARE\Classes\Directory\shell\PowerShellAsAdmin)",
                 R"(SOFTWARE\Classes\Drive\shell\PowerShellAsAdmin)" })
            {
                const std::string commandKey = std::string(key) + "\\command";
                apply.push_back(regSz(LM, key, "", "PowerShell Here as Admin"));
                apply.push_back(regSz(LM, key, "Icon", "powershell.exe"));
                apply.push_back(regSz(LM, key, "HasLUAShield", ""));
                apply.push_back(regSz(LM, commandKey.c_str(), "",
                    R"(powershell.exe -NoProfile -Command "Start-Process powershell.exe -Verb RunAs -WorkingDirectory (Get-Location).ProviderPath")"));
                revert.push_back(regDelKey(LM, key));
            }
            out.push_back({
                .id = "ctx-powershell-admin", .name = "Add PowerShell Here as Admin",
                .summary = "Open elevated PowerShell from the desktop, a folder or a drive",
                .details = "Adds the Windows PowerShell shortcut visible in the X-Lite 22H2 desktop and File Explorer. Windows asks for administrator approval when you use it.",
                .cat = Category::ContextMenu, .tier = Tier::Recommended, .src = Source::XLiteImage,
                .presets = P_LOOK,
                .apply = std::move(apply), .revert = std::move(revert),
            });
        }
        {
            std::vector<Action> apply, revert;
            for (const char* key : { R"(SOFTWARE\Classes\*\shell\runas)", R"(SOFTWARE\Classes\Directory\shell\runas)" })
            {
                const std::string commandKey = std::string(key) + "\\command";
                apply.push_back(regSz(LM, key, "", "Take Ownership"));
                apply.push_back(regSz(LM, key, "HasLUAShield", ""));
                apply.push_back(regSz(LM, key, "NoWorkingDirectory", ""));
                apply.push_back(regSz(LM, commandKey.c_str(), "", R"(takeown.exe /f "%1")"));
                apply.push_back(regSz(LM, commandKey.c_str(), "IsolatedCommand", R"(takeown.exe /f "%1")"));
                revert.push_back(regDelKey(LM, key));
            }
            out.push_back({
                .id = "ctx-take-ownership", .name = "Add Take Ownership",
                .summary = "File and folder shortcut to take ownership of the selected item",
                .details = "Adds the context menu item seen in X-Lite. Using it elevates Windows takeown for the selected file or folder only.",
                .warning = "Taking ownership changes the item's owner. XO's undo restores the menu entry.",
                .cat = Category::ContextMenu, .tier = Tier::Aggressive, .src = Source::XLiteImage,
                .apply = std::move(apply), .revert = std::move(revert),
            });
        }

        // =====================================================================================
        // APPS
        // =====================================================================================
        out.push_back({
            .id = "wmp-privacy", .name = "Skip Media Player privacy prompt",
            .summary = "Legacy Windows Media Player opens without its first-run dialog",
            .details = "Sets the GroupPrivacyAcceptance policy. Set in the image's HKLM policies.",
            .cat = Category::Apps, .tier = Tier::Recommended, .src = Source::XLiteImage,
            .flags = F_REVERT_DELETES,
            .apply = { reg(LM, R"(SOFTWARE\Policies\Microsoft\WindowsMediaPlayer)", "GroupPrivacyAcceptance", 1) },
        });
        out.push_back({
            .id = "onedrive-startup", .name = "Stop OneDrive at sign-in",
            .summary = "OneDrive and its first-run setup no longer start when you sign in",
            .details = "Marks the OneDrive and OneDriveSetup startup entries as disabled in StartupApproved, exactly as the image does (and as Task Manager's Startup tab does). The Run entries stay, files stay put, and OneDrive still starts from Start. Switching it off re-enables them.",
            .cat = Category::Apps, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .presets = P_PERFORMANCE | P_PRIVACY, .flags = F_REVERT_DELETES | F_SIGNOUT,
            .apply  = {
                regBin(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run)", "OneDrive", "030000000000000000000000"),
                regBin(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run)", "OneDriveSetup", "030000000000000000000000"),
            },
        });
        out.push_back({
            .id = "appx-debloat", .name = "Remove bundled consumer apps",
            .summary = "Removes 22 inbox apps such as Teams, Outlook, Clipchamp and Widgets",
            .details = "Removes for all users and deprovisions Teams, new Outlook, Clipchamp, Bing News, Weather and Search, Get Help, Microsoft 365, Solitaire, Sticky Notes, Power Automate, To Do, Dev Home, Clock, Camera, Feedback Hub, Sound Recorder, Media Player, Quick Assist, Phone Link with Cross Device, and the Widgets board. All 22 are deprovisioned in the image.",
            .warning = "One-way in XO: reinstall apps from the Microsoft Store or winget.",
            .cat = Category::Apps, .tier = Tier::Destructive, .src = Source::XLiteImage,
            .apply = {
                appx("MSTeams"),
                appx("Microsoft.OutlookForWindows"),
                appx("Clipchamp.Clipchamp"),
                appx("Microsoft.BingNews"),
                appx("Microsoft.BingWeather"),
                appx("Microsoft.BingSearch"),
                appx("Microsoft.GetHelp"),
                appx("Microsoft.MicrosoftOfficeHub"),
                appx("Microsoft.MicrosoftSolitaireCollection"),
                appx("Microsoft.MicrosoftStickyNotes"),
                appx("Microsoft.PowerAutomateDesktop"),
                appx("Microsoft.Todos"),
                appx("Microsoft.Windows.DevHome"),
                appx("Microsoft.WindowsAlarms"),
                appx("Microsoft.WindowsCamera"),
                appx("Microsoft.WindowsFeedbackHub"),
                appx("Microsoft.WindowsSoundRecorder"),
                appx("Microsoft.ZuneMusic"),
                appx("MicrosoftCorporationII.QuickAssist"),
                appx("Microsoft.YourPhone"),
                appx("MicrosoftWindows.CrossDevice"),
                appx("MicrosoftWindows.Client.WebExperience"),
            },
        });
        out.push_back({
            .id = "appx-tools", .name = "Remove inbox tool apps",
            .summary = "Removes Photos, Paint, Notepad, Calculator, Snipping Tool and Terminal",
            .details = "Removes the Store versions of these tools for all users and deprovisions them, as the image does; classic notepad.exe and the console host keep working. The image adds a classic Calculator and Everything search instead, which XO does not install.",
            .warning = "One-way in XO: reinstall the apps from the Microsoft Store or winget.",
            .cat = Category::Apps, .tier = Tier::Destructive, .src = Source::XLiteImage,
            .apply = {
                appx("Microsoft.Windows.Photos"),
                appx("Microsoft.Paint"),
                appx("Microsoft.WindowsNotepad"),
                appx("Microsoft.WindowsCalculator"),
                appx("Microsoft.ScreenSketch"),
                appx("Microsoft.WindowsTerminal"),
            },
        });
        out.push_back({
            .id = "appx-xbox", .name = "Remove Xbox apps",
            .summary = "Removes the Xbox app, Game Bar, Xbox identity provider and overlays",
            .details = "Removes GamingApp, XboxGamingOverlay, XboxSpeechToTextOverlay, Xbox.TCUI and XboxIdentityProvider, and points ms-gamebar links at systray.exe so games do not pop up 'get an app' dialogs. Game Pass and Xbox sign-in in games stop working. From the image, whose ms-gamebar command value is malformed; XO writes a working one.",
            .warning = "One-way in XO: reinstall the Xbox apps from the Microsoft Store.",
            .cat = Category::Apps, .tier = Tier::Destructive, .src = Source::XLiteImage,
            .apply = {
                appx("Microsoft.GamingApp"),
                appx("Microsoft.XboxGamingOverlay"),
                appx("Microsoft.XboxSpeechToTextOverlay"),
                appx("Microsoft.Xbox.TCUI"),
                appx("Microsoft.XboxIdentityProvider"),
                regSz(LM, R"(SOFTWARE\Classes\ms-gamebar)", "", "URL:ms-gamebar"),
                regSz(LM, R"(SOFTWARE\Classes\ms-gamebar)", "URL Protocol", ""),
                regSz(LM, R"(SOFTWARE\Classes\ms-gamebar)", "NoOpenWith", ""),
                regExpand(LM, R"(SOFTWARE\Classes\ms-gamebar\shell\open\command)", "", R"(%SystemRoot%\System32\systray.exe)"),
                regSz(LM, R"(SOFTWARE\Classes\ms-gamebarservices)", "", "URL:ms-gamebarservices"),
                regSz(LM, R"(SOFTWARE\Classes\ms-gamebarservices)", "URL Protocol", ""),
                regSz(LM, R"(SOFTWARE\Classes\ms-gamebarservices)", "NoOpenWith", ""),
                regExpand(LM, R"(SOFTWARE\Classes\ms-gamebarservices\shell\open\command)", "", R"(%SystemRoot%\System32\systray.exe)"),
            },
        });
        out.push_back({
            .id = "appx-extensions", .name = "Remove extra media extensions",
            .summary = "Removes AV1, MPEG-2, RAW image, AVC encoder and app-compat packages",
            .details = "Removes AV1VideoExtension, MPEG2VideoExtension, RawImageExtension, AVCEncoderVideoExtension and ApplicationCompatibilityEnhancements, so AV1 and MPEG-2 playback and RAW photo previews stop working in inbox apps. Deprovisioned in the image, which keeps the HEIF, HEVC, VP9, WebP and Web Media extensions.",
            .warning = "One-way in XO: reinstall the extensions from the Microsoft Store.",
            .cat = Category::Apps, .tier = Tier::Destructive, .src = Source::XLiteImage,
            .apply = {
                appx("Microsoft.AV1VideoExtension"),
                appx("Microsoft.MPEG2VideoExtension"),
                appx("Microsoft.RawImageExtension"),
                appx("Microsoft.AVCEncoderVideoExtension"),
                appx("Microsoft.ApplicationCompatibilityEnhancements"),
            },
        });
        out.push_back({
            .id = "store-remove", .name = "Remove Microsoft Store",
            .summary = "Removes the Store app; StorePurchaseApp and winget stay",
            .details = "Removes Microsoft.WindowsStore for all users and deprovisions it, as the image does (it ships MS_Store.msix to reinstall). Store apps stop updating and the msstore winget source stops working.",
            .warning = "One-way in XO: reinstalling the Store needs its .msix package and dependencies.",
            .cat = Category::Apps, .tier = Tier::Destructive, .src = Source::XLiteImage,
            .apply = { appx("Microsoft.WindowsStore") },
        });
        out.push_back({
            .id = "onedrive-remove", .name = "Remove Microsoft OneDrive",
            .summary = "Uninstalls the OneDrive sync app using Microsoft's installer",
            .details = "Uses the registered Microsoft OneDrive setup program to uninstall the sync client. OneDrive folders and files stay in place.",
            .warning = "OneDrive stops syncing. Finish pending syncs first. Reinstall OneDrive to resume syncing.",
            .cat = Category::Apps, .tier = Tier::Destructive, .src = Source::Community,
            .flags = F_APP_PICK,
            .apply = {
                ps(R"PS($ErrorActionPreference = 'Stop'
$roots = @('HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*',
           'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*',
           'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\*')
$clients = @("$env:LOCALAPPDATA\Microsoft\OneDrive\OneDrive.exe",
             "$env:ProgramFiles\Microsoft OneDrive\OneDrive.exe",
             "$([Environment]::GetEnvironmentVariable('ProgramFiles(x86)'))\Microsoft OneDrive\OneDrive.exe")
function Test-OneDriveClient {
    foreach ($client in $clients) {
        if (Test-Path -LiteralPath $client -PathType Leaf) { return $true }
    }
    return $false
}
if (-not (Test-OneDriveClient)) { exit 0 }
$entries = @(Get-ItemProperty -Path $roots -ErrorAction SilentlyContinue |
    Where-Object DisplayName -eq 'Microsoft OneDrive')
if (-not $entries) { throw 'OneDrive is present but has no registered uninstaller.' }
$setups = foreach ($entry in $entries) {
    if ($entry.UninstallString -notmatch '^\s*"([^"]+\\OneDriveSetup\.exe)"\s+/uninstall\s*$') {
        throw 'The registered OneDrive uninstall command could not be verified.'
    }
    $path = $Matches[1]
    $signature = Get-AuthenticodeSignature -LiteralPath $path
    if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch 'Microsoft Corporation') {
        throw 'The registered OneDrive setup program does not have a valid Microsoft signature.'
    }
    $path
}
foreach ($setup in ($setups | Select-Object -Unique)) {
    $result = Start-Process -FilePath $setup -ArgumentList '/uninstall' -WindowStyle Hidden -Wait -PassThru
    if ($result.ExitCode -ne 0) { throw "OneDrive setup returned exit code $($result.ExitCode)." }
}
for ($attempt = 0; $attempt -lt 15 -and (Test-OneDriveClient); $attempt++) {
    Start-Sleep -Seconds 1
}
if (Test-OneDriveClient) { throw 'The OneDrive client is still present after setup finished.' }
)PS", "Run the Microsoft OneDrive uninstaller"),
            },
            .detect = {
                probeAbsent(R"(%LOCALAPPDATA%\Microsoft\OneDrive\OneDrive.exe)"),
                probeAbsent(R"(%ProgramFiles%\Microsoft OneDrive\OneDrive.exe)"),
                probeAbsent(R"(%ProgramFiles(x86)%\Microsoft OneDrive\OneDrive.exe)"),
            },
        });
        constexpr const char* edgeUninstall = R"(SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\Microsoft Edge)";
        constexpr const char* edgeClient = R"(SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\Clients\{56EB18F8-B008-4CBD-B6D2-8C97FE7E9062})";
        constexpr const char* edgeClientState = R"(SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\ClientState\{56EB18F8-B008-4CBD-B6D2-8C97FE7E9062})";
        constexpr const char* edgeClientStateMedium = R"(SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\ClientStateMedium\{56EB18F8-B008-4CBD-B6D2-8C97FE7E9062})";
        out.push_back({
            .id = "edge-remove", .name = "Remove Microsoft Edge",
            .summary = "Removes the Edge browser and keeps the WebView2 runtime",
            .details = "Tries Microsoft's signed uninstaller first. If Windows blocks it, XO moves the desktop browser files to a recovery folder, then removes Edge's app package and browser-specific registrations.",
            .warning = "Windows Update may reinstall Edge. Edge-only links stop working. Reinstall Edge to restore the app. Fallback recovery files are stored in ProgramData\\XO.",
            .cat = Category::Apps, .tier = Tier::Destructive, .src = Source::XLiteImage,
            .flags = F_APP_PICK,
            .apply = {
                ps(R"PS($ErrorActionPreference = 'Stop'
$programs = [Environment]::GetFolderPath('ProgramFilesX86')
$edge = Join-Path $programs 'Microsoft\Edge\Application'
$browser = Join-Path $edge 'msedge.exe'
$uninstall = 'SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\Microsoft Edge'
$product = '{56EB18F8-B008-4CBD-B6D2-8C97FE7E9062}'
$edgeUpdate = 'SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate'
$keys = @($uninstall, "$edgeUpdate\Clients\$product", "$edgeUpdate\ClientState\$product", "$edgeUpdate\ClientStateMedium\$product")
$packageName = 'Microsoft.MicrosoftEdge.Stable'

if (Test-Path -LiteralPath $browser -PathType Leaf) {
    # Check the browser and all parent directories before running elevated setup or moving files.
    for ($item = Get-Item -LiteralPath $browser; $item; $item = $(if ($item -is [IO.FileInfo]) { $item.Directory } else { $item.Parent })) {
        if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) {
            throw 'The Edge installation path contains a reparse point.'
        }
    }
    $setup = Get-ChildItem "$edge\*\Installer\setup.exe" -File -ErrorAction SilentlyContinue |
        Where-Object { $_.Directory.Parent.Name -match '^\d+\.\d+\.\d+\.\d+$' } |
        Sort-Object { [version]$_.Directory.Parent.Name } -Descending |
        Select-Object -First 1
    if (-not $setup) { throw 'Edge setup.exe not found.' }
    foreach ($item in $setup, $setup.Directory, $setup.Directory.Parent) {
        if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) {
            throw 'The Edge setup path contains a reparse point.'
        }
    }
    $signature = Get-AuthenticodeSignature -LiteralPath $setup.FullName
    if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch 'Microsoft Corporation') {
        throw 'The Edge setup program does not have a valid Microsoft signature.'
    }
    $result = Start-Process -FilePath $setup.FullName -ArgumentList '--uninstall --msedge --channel=stable --system-level --force-uninstall --verbose-logging' -WindowStyle Hidden -Wait -PassThru
    if ($result.ExitCode -notin 0,19,93) { throw "The Microsoft Edge uninstaller returned $($result.ExitCode)." }
    if ($result.ExitCode -in 0,19 -and (Test-Path -LiteralPath $browser)) {
        throw 'The Microsoft uninstaller finished but Edge is still present.'
    }
}
$moveBrowser = Test-Path -LiteralPath $browser -PathType Leaf
if ($moveBrowser -and (Get-Process msedge -ErrorAction SilentlyContinue)) {
    throw 'Close Microsoft Edge and retry the removal.'
}
$packages = @(Get-AppxPackage -AllUsers -Name $packageName | Where-Object Name -eq $packageName)
foreach ($package in $packages) {
    if ($package.NonRemovable -or $package.PublisherId -ne '8wekyb3d8bbwe') { throw 'The Edge app package did not verify.' }
}
$keys = @($keys | Where-Object { Test-Path -LiteralPath "HKLM:\$_" })
if (-not $moveBrowser -and -not $packages.Count -and -not $keys.Count) { exit 0 }

$backupRoot = Join-Path ([Environment]::GetFolderPath('CommonApplicationData')) 'XO'
$root = Get-Item -LiteralPath $backupRoot
if ($root.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'The XO backup path is redirected.' }
$acl = Get-Acl -LiteralPath $backupRoot
$owner = $acl.GetOwner([Security.Principal.SecurityIdentifier]).Value
if (-not $acl.AreAccessRulesProtected -or $owner -notin 'S-1-5-32-544','S-1-5-18') {
    throw 'The XO backup folder does not have its expected protection.'
}
$backup = Join-Path $backupRoot ('Edge-removal-' + [Guid]::NewGuid().ToString('N'))
New-Item -Path $backup -ItemType Directory | Out-Null
$backupApp = Join-Path $backup 'Application'
$reg = Join-Path ([Environment]::SystemDirectory) 'reg.exe'
foreach ($key in $keys) {
    $name = Split-Path (Split-Path $key -Parent) -Leaf
    & $reg export "HKLM\$key" (Join-Path $backup "$name.reg") | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "Could not back up $key." }
}

# The browser's package and registry entries are separate from the WebView2 runtime.
$moved = $false
$removedKeys = @()
try {
    if ($moveBrowser) {
        [IO.Directory]::Move($edge, $backupApp)
        $moved = $true
    }
    foreach ($key in $keys) {
        $removedKeys += $key
        Remove-Item -LiteralPath "HKLM:\$key" -Recurse
    }
    foreach ($package in $packages) {
        Remove-AppxPackage -Package $package.PackageFullName -AllUsers
    }
    if (Get-AppxPackage -AllUsers -Name $packageName | Where-Object Name -eq $packageName) {
        throw 'The Edge app package is still registered.'
    }
} catch {
    foreach ($key in $removedKeys) {
        $name = Split-Path (Split-Path $key -Parent) -Leaf
        & $reg import (Join-Path $backup "$name.reg") | Out-Null
        if ($LASTEXITCODE -ne 0) { Write-Warning "Could not restore $key from $backup." }
    }
    if ($moved -and -not (Test-Path -LiteralPath $edge)) { [IO.Directory]::Move($backupApp, $edge) }
    throw
}
try {
    $shell = New-Object -ComObject WScript.Shell
    foreach ($folder in 'CommonPrograms','Programs','CommonDesktopDirectory','Desktop') {
        $parent = [Environment]::GetFolderPath($folder)
        if (-not $parent) { continue }
        $shortcut = Join-Path $parent 'Microsoft Edge.lnk'
        if ((Test-Path -LiteralPath $shortcut -PathType Leaf) -and $shell.CreateShortcut($shortcut).TargetPath -ieq $browser) {
            Move-Item -LiteralPath $shortcut -Destination (Join-Path $backup "$folder.lnk")
        }
    }
} catch {
    Write-Warning "Could not move an Edge shortcut: $_"
}
)PS", "Remove Microsoft Edge browser and app registration"),
            },
            .detect = {
                probeAbsent(R"(%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe)"),
                regDelKey(LM, edgeUninstall),
                regDelKey(LM, edgeClient),
                regDelKey(LM, edgeClientState),
                regDelKey(LM, edgeClientStateMedium),
            },
        });

        // =====================================================================================
        // WINDOWS UPDATE
        // =====================================================================================
        out.push_back({
            .id = "wu-off", .name = "Turn off automatic updates",
            .summary = "Windows Update no longer scans for or installs updates on its own",
            .details = "Sets the NoAutoUpdate policy and changes the Update Orchestrator (UsoSvc) from Automatic to Manual, as in the image. You can still check for updates by hand in Settings.",
            .warning = "Security updates are no longer installed automatically; check for updates yourself regularly.",
            .cat = Category::Updates, .tier = Tier::Destructive, .src = Source::XLiteImage,
            .apply  = {
                reg(LM, POL_WU_AU, "NoAutoUpdate", 1),
                svc("UsoSvc", START_MANUAL),
            },
            .revert = {
                regDel(LM, POL_WU_AU, "NoAutoUpdate"),
                svc("UsoSvc", START_AUTO),
            },
        });
        out.push_back({
            .id = "wu-pin", .name = "Stay on Windows 11 25H2",
            .summary = "Feature updates beyond 25H2 are not offered",
            .details = "Sets ProductVersion, TargetReleaseVersion and TargetReleaseVersionInfo=25H2, Microsoft's documented feature-update pin; monthly security updates still install. Set in the image's WindowsUpdate policies.",
            .warning = "Remove the pin before 25H2 support ends, or the PC stops getting security updates.",
            .cat = Category::Updates, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .flags = F_REVERT_DELETES | F_WIN11, .minBuild = 26200,
            .apply = {
                regSz(LM, POL_WU, "ProductVersion", "Windows 11"),
                reg(LM, POL_WU, "TargetReleaseVersion", 1),
                regSz(LM, POL_WU, "TargetReleaseVersionInfo", "25H2"),
            },
        });
        out.push_back({
            .id = "wu-pause", .name = "Pause updates until 3000",
            .summary = "Pauses quality and feature updates indefinitely",
            .details = "Writes Windows Update's own pause values (pause ends 3000-07-11, maximum pause 3654 days), so Settings shows updates as paused. Resume in Settings or revert to undo. Set in the image.",
            .warning = "No updates of any kind, including security fixes, are installed while paused.",
            .cat = Category::Updates, .tier = Tier::Destructive, .src = Source::XLiteImage,
            .apply = {
                reg(LM, K_WU_UX, "FlightSettingsMaxPauseDays", 3654),
                regSz(LM, K_WU_UX, "PauseFeatureUpdatesStartTime", "2023-08-05T23:00:00Z"),
                regSz(LM, K_WU_UX, "PauseFeatureUpdatesEndTime", "3000-07-11T22:00:00Z"),
                regSz(LM, K_WU_UX, "PauseQualityUpdatesStartTime", "2023-08-05T23:00:00Z"),
                regSz(LM, K_WU_UX, "PauseQualityUpdatesEndTime", "3000-07-11T22:00:00Z"),
                regSz(LM, K_WU_UX, "PauseUpdatesStartTime", "2023-08-05T23:00:00Z"),
                regSz(LM, K_WU_UX, "PauseUpdatesExpiryTime", "3000-07-11T22:00:00Z"),
            },
            // Windows Update also caches the pause in UpdatePolicy\Settings: clear both so updates really resume.
            .revert = {
                regDel(LM, K_WU_UX, "FlightSettingsMaxPauseDays"),
                regDel(LM, K_WU_UX, "PauseFeatureUpdatesStartTime"),
                regDel(LM, K_WU_UX, "PauseFeatureUpdatesEndTime"),
                regDel(LM, K_WU_UX, "PauseQualityUpdatesStartTime"),
                regDel(LM, K_WU_UX, "PauseQualityUpdatesEndTime"),
                regDel(LM, K_WU_UX, "PauseUpdatesStartTime"),
                regDel(LM, K_WU_UX, "PauseUpdatesExpiryTime"),
                regDel(LM, R"(SOFTWARE\Microsoft\WindowsUpdate\UpdatePolicy\Settings)", "PausedFeatureStatus"),
                regDel(LM, R"(SOFTWARE\Microsoft\WindowsUpdate\UpdatePolicy\Settings)", "PausedQualityStatus"),
                regDel(LM, R"(SOFTWARE\Microsoft\WindowsUpdate\UpdatePolicy\Settings)", "PausedFeatureDate"),
                regDel(LM, R"(SOFTWARE\Microsoft\WindowsUpdate\UpdatePolicy\Settings)", "PausedQualityDate"),
            },
        });
        out.push_back({
            .id = "mrt-off", .name = "Block MSRT from Windows Update",
            .summary = "Malicious Software Removal Tool is not delivered by Windows Update",
            .details = "Sets the DontOfferThroughWUAU policy, so the monthly MSRT malware scan is no longer downloaded and run. Set in the image's HKLM policies.",
            .cat = Category::Updates, .tier = Tier::Aggressive, .src = Source::XLiteImage,
            .flags = F_REVERT_DELETES,
            .apply = { reg(LM, R"(SOFTWARE\Policies\Microsoft\MRT)", "DontOfferThroughWUAU", 1) },
        });
        out.push_back({
            .id = "update-svc", .name = "Turn off Windows Update service",
            .summary = "Disables wuauserv and BITS (PhoenixOS UpdateSVC OFF)",
            .details = "Disables and stops Windows Update and BITS like the toolkit's UpdateSVC OFF.cmd; revert sets both back to Manual like UpdateSVC ON.cmd, which is also the stock and image state. The toolkit also stops UsoSvc, which XO leaves to Turn off automatic updates.",
            .warning = "No Windows, Store or Defender updates at all, and Windows Update Medic may switch the service back on.",
            .cat = Category::Updates, .tier = Tier::Destructive, .src = Source::XLiteToolkit,
            .flags = F_TOOLKIT,
            .apply  = {
                svc("wuauserv", START_DISABLED, true),
                svc("BITS", START_DISABLED, true),
            },
            .revert = {
                svc("wuauserv", START_MANUAL),
                svc("BITS", START_MANUAL),
            },
        });
    }
}
