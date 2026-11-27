// XO — curated extras: well-known Windows 11 24H2/25H2 privacy, AI, performance and interface
// tweaks that the X-Lite "Optimum 11 25H2" image does NOT apply. Sources and confidence for every
// entry are listed in docs/EXTRAS-SOURCES.md. No value here duplicates a value, service, task or
// package that X-Lite already sets (see analysis/TWEAK-INVENTORY.md and X-LITE-RECON.md).
//
// Rules followed:
//  - Policies under ...\Policies\... revert by deletion (F_REVERT_DELETES).
//  - Non-policy settings carry an explicit .revert that restores the Windows default.
//  - Only registry and AppX actions, so every tweak is observable without a .detect list.
//  - Only policies that Windows 11 Pro honours (Enterprise/Education-only policies are left out).
#include "catalog_dsl.h"

namespace xo
{
    namespace
    {
        // ---- key paths (HKLM unless the comment says HKCU) -------------------------------------
        constexpr const char* K_PAINT        = R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Policies\Paint)";
        constexpr const char* K_NOTEPAD      = R"(SOFTWARE\Policies\WindowsNotepad)";
        constexpr const char* K_COPILOT      = R"(Software\Policies\Microsoft\Windows\WindowsCopilot)";       // HKCU
        constexpr const char* K_APPPRIVACY   = R"(SOFTWARE\Policies\Microsoft\Windows\AppPrivacy)";
        constexpr const char* K_ADVINFO      = R"(SOFTWARE\Policies\Microsoft\Windows\AdvertisingInfo)";
        constexpr const char* K_POL_SYSTEM   = R"(SOFTWARE\Policies\Microsoft\Windows\System)";
        constexpr const char* K_INPUTPERS    = R"(SOFTWARE\Policies\Microsoft\InputPersonalization)";
        constexpr const char* K_TEXTINPUT    = R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Policies\TextInput)";
        constexpr const char* K_ACCOUNTNOTIF = R"(Software\Policies\Microsoft\Windows\CurrentVersion\AccountNotifications)"; // HKCU
        constexpr const char* K_POL_WINEXP   = R"(Software\Policies\Microsoft\Windows\Explorer)";             // HKLM and HKCU
        constexpr const char* K_WSEARCH      = R"(SOFTWARE\Policies\Microsoft\Windows\Windows Search)";
        constexpr const char* K_FINDMY       = R"(SOFTWARE\Policies\Microsoft\FindMyDevice)";
        constexpr const char* K_INTL_PROFILE = R"(Control Panel\International\User Profile)";                 // HKCU
        constexpr const char* K_DSH          = R"(SOFTWARE\Policies\Microsoft\Dsh)";
        constexpr const char* K_OFF_TELEM    = R"(Software\Policies\Microsoft\office\common\clienttelemetry)"; // HKCU
        constexpr const char* K_OFF_PRIVACY  = R"(Software\Policies\Microsoft\office\16.0\common\privacy)";   // HKCU
        constexpr const char* K_OFF_FEEDBACK = R"(Software\Policies\Microsoft\office\16.0\common\feedback)";  // HKCU
        constexpr const char* K_GAMEDVR      = R"(SOFTWARE\Policies\Microsoft\Windows\GameDVR)";
        constexpr const char* K_BAGS_ALL     = R"(Software\Classes\Local Settings\Software\Microsoft\Windows\Shell\Bags\AllFolders\Shell)"; // HKCU
        constexpr const char* K_TASKBAR_DEV  = R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Advanced\TaskbarDeveloperSettings)"; // HKCU
        constexpr const char* K_MOUSE        = R"(Control Panel\Mouse)";                                      // HKCU
        constexpr const char* K_STICKYKEYS   = R"(Control Panel\Accessibility\StickyKeys)";                   // HKCU
        constexpr const char* K_EXPLORER     = R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer)";       // HKCU
        constexpr const char* K_CLSID_GALLERY = R"(Software\Classes\CLSID\{e88865ea-0e1c-4e20-9aa6-edcd0212c87c})"; // HKCU
        constexpr const char* K_CLSID_HOME    = R"(Software\Classes\CLSID\{f874310e-b6b7-47dc-bc84-b9e6b38f5903})"; // HKCU
        constexpr const char* K_ONEDRIVE     = R"(SOFTWARE\Policies\Microsoft\Windows\OneDrive)";
        constexpr const char* K_DELIVERYOPT  = R"(SOFTWARE\Policies\Microsoft\Windows\DeliveryOptimization)";
        constexpr const char* K_TERMSRV      = R"(SOFTWARE\Policies\Microsoft\Windows NT\Terminal Services)";
        constexpr const char* K_FILESYSTEM   = R"(SYSTEM\CurrentControlSet\Control\FileSystem)";
    }

    void add_extras(std::vector<Tweak>& out)
    {
        using namespace xo::dsl;

        // =========================================================================================
        // AI
        // =========================================================================================
        out.push_back({
            .id = "recall-off", .name = "Turn off Recall",
            .summary = "Stop Recall snapshots and remove the Recall component",
            .details = "Sets the Windows AI policies DisableAIDataAnalysis=1 (no snapshots are saved) and "
                       "AllowRecallEnablement=0 (the Recall optional component is disabled and its files are removed "
                       "after a restart). Recall only exists on Copilot+ PCs; to use it again, revert and turn Recall "
                       "back on in Windows Features.",
            .warning = "Recall snapshots already saved on this PC are deleted.",
            .cat = Category::AI, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_PRIVACY, .flags = F_REVERT_DELETES | F_REBOOT | F_WIN11, .minBuild = 26100,
            .apply = {
                reg(LM, POL_WINDOWSAI, "DisableAIDataAnalysis", 1),
                reg(LM, POL_WINDOWSAI, "AllowRecallEnablement", 0),
            },
        });

        out.push_back({
            .id = "click-to-do-off", .name = "Turn off Click to Do",
            .summary = "Remove Click to Do, the on-screen AI actions overlay",
            .details = "Sets the DisableClickToDo policy for all users. Click to Do and all of its entry points are "
                       "removed; it takes a screenshot and analyzes it to suggest actions, mainly on Copilot+ PCs.",
            .cat = Category::AI, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_PRIVACY, .flags = F_REVERT_DELETES | F_SIGNOUT | F_WIN11, .minBuild = 26100,
            .apply = { reg(LM, POL_WINDOWSAI, "DisableClickToDo", 1) },
        });

        out.push_back({
            .id = "copilot-policy-off", .name = "Turn off Copilot (legacy policy)",
            .summary = "Set the TurnOffWindowsCopilot user policy",
            .details = "Sets the per-user TurnOffWindowsCopilot policy, which hides the old Copilot pane and its "
                       "taskbar button and stops an upgrade from installing the Copilot app. Microsoft has deprecated "
                       "it and it does not affect the newer Copilot app; remove that app with the app removal tweak.",
            .cat = Category::AI, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_PRIVACY, .flags = F_REVERT_DELETES | F_EXPLORER,
            .apply = { reg(CU, K_COPILOT, "TurnOffWindowsCopilot", 1) },
        });

        out.push_back({
            .id = "paint-ai-off", .name = "Turn off AI in Paint",
            .summary = "Disable Cocreator, Image Creator and generative fill in Paint",
            .details = "Sets the three Paint policies DisableCocreator, DisableImageCreator and DisableGenerativeFill. "
                       "The AI buttons disappear from Paint; normal drawing and editing are unchanged.",
            .cat = Category::AI, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_PRIVACY, .flags = F_REVERT_DELETES | F_WIN11, .minBuild = 22621,
            .apply = {
                reg(LM, K_PAINT, "DisableCocreator", 1),
                reg(LM, K_PAINT, "DisableImageCreator", 1),
                reg(LM, K_PAINT, "DisableGenerativeFill", 1),
            },
        });

        out.push_back({
            .id = "notepad-ai-off", .name = "Turn off AI in Notepad",
            .summary = "Disable Rewrite, Summarize and other Copilot tools in Notepad",
            .details = "Sets the Notepad policy DisableAIFeatures=1 (Notepad 11.2503.16 or later). The Copilot-powered "
                       "writing features are removed; plain text editing is unchanged.",
            .cat = Category::AI, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_PRIVACY, .flags = F_REVERT_DELETES | F_WIN11, .minBuild = 22621,
            .apply = { reg(LM, K_NOTEPAD, "DisableAIFeatures", 1) },
        });

        out.push_back({
            .id = "ai-models-deny", .name = "Block apps from Windows AI models",
            .summary = "Deny all apps access to on-device text and image generation",
            .details = "Sets the App Privacy policy LetAppsAccessSystemAIModels to Force Deny (2), which locks "
                       "Settings > Privacy > Text and image generation off. Apps that bring their own or cloud AI "
                       "are not affected.",
            .cat = Category::AI, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_PRIVACY, .flags = F_REVERT_DELETES | F_WIN11, .minBuild = 26100,
            .apply = { reg(LM, K_APPPRIVACY, "LetAppsAccessSystemAIModels", 2) },
        });

        out.push_back({
            .id = "edge-ai-off", .name = "Turn off Edge on-device AI",
            .summary = "Edge stops downloading its local AI model and AI history search",
            .details = "Sets GenAILocalFoundationalModelSettings=1 (Edge does not download its on-device AI model and "
                       "deletes one already downloaded) and EdgeHistoryAISearchEnabled=0 (history search matches exact "
                       "words only). Edge shows 'managed by your organization'; the history setting does not apply to "
                       "profiles signed in with a personal Microsoft account.",
            .cat = Category::AI, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = {
                reg(LM, POL_EDGE, "GenAILocalFoundationalModelSettings", 1),
                reg(LM, POL_EDGE, "EdgeHistoryAISearchEnabled", 0),
            },
        });

        out.push_back({
            .id = "edge-sidebar-off", .name = "Hide the Edge sidebar",
            .summary = "Remove the Edge sidebar and the Copilot pane it hosts",
            .details = "Sets HubsSidebarEnabled=0, so the sidebar never shows. Edge ignores this policy for profiles "
                       "signed in with a personal Microsoft account, and since Edge 141 the Copilot toolbar button can "
                       "only be hidden by policy for work accounts.",
            .cat = Category::AI, .tier = Tier::Aggressive, .src = Source::Microsoft,
            .presets = P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(LM, POL_EDGE, "HubsSidebarEnabled", 0) },
        });

        // =========================================================================================
        // Privacy
        // =========================================================================================
        out.push_back({
            .id = "advertising-id-policy", .name = "Turn off advertising ID (policy)",
            .summary = "Apps can no longer use the advertising ID for targeted ads",
            .details = "Sets the 'Turn off the advertising ID' policy (DisabledByGroupPolicy=1) for every user. Ads in "
                       "apps become non-personalized and the Settings switch is locked off.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(LM, K_ADVINFO, "DisabledByGroupPolicy", 1) },
        });

        out.push_back({
            .id = "activity-history-off", .name = "Turn off activity history",
            .summary = "Windows stops recording and uploading your activity history",
            .details = "Sets the policies EnableActivityFeed=0, PublishUserActivities=0 and UploadUserActivities=0. "
                       "Windows and apps stop logging which apps, files and sites you use for activity history.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = {
                reg(LM, K_POL_SYSTEM, "EnableActivityFeed", 0),
                reg(LM, K_POL_SYSTEM, "PublishUserActivities", 0),
                reg(LM, K_POL_SYSTEM, "UploadUserActivities", 0),
            },
        });

        out.push_back({
            .id = "online-speech-off", .name = "Turn off online speech recognition",
            .summary = "Your voice is not sent to Microsoft cloud speech services",
            .details = "Sets the AllowInputPersonalization policy to 0, so online speech recognition cannot be turned "
                       "on. Cloud dictation such as voice typing stops working; Voice Access and other on-device speech "
                       "features keep working.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(LM, K_INPUTPERS, "AllowInputPersonalization", 0) },
        });

        out.push_back({
            .id = "typing-data-off", .name = "Stop sending typing and ink data",
            .summary = "Typing and handwriting samples are not sent to Microsoft",
            .details = "Sets the 'Improve inking and typing recognition' policy (AllowLinguisticDataCollection=0), which "
                       "locks off sending typing and inking data to Microsoft. Local suggestions and handwriting "
                       "recognition keep working.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(LM, K_TEXTINPUT, "AllowLinguisticDataCollection", 0) },
        });

        out.push_back({
            .id = "feedback-prompts-off", .name = "Turn off feedback prompts",
            .summary = "Windows stops asking for feedback in notifications",
            .details = "Sets the DoNotShowFeedbackNotifications policy, so Windows no longer pops up feedback "
                       "requests. Feedback Hub still works if you open it yourself.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(LM, POL_DATACOLLECTION, "DoNotShowFeedbackNotifications", 1) },
        });

        out.push_back({
            .id = "tailored-suggestions-policy", .name = "Lock off tailored suggestions",
            .summary = "No third-party or diagnostic-data based suggestions in Windows",
            .details = "Sets the user policies DisableThirdPartySuggestions and DisableTailoredExperiencesWithDiagnosticData. "
                       "Windows stops suggesting third-party content and does not use diagnostic data for tips and "
                       "offers; X-Lite only switches the matching Settings toggle off, this locks it.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = {
                reg(CU, POL_CLOUDCONTENT, "DisableThirdPartySuggestions", 1),
                reg(CU, POL_CLOUDCONTENT, "DisableTailoredExperiencesWithDiagnosticData", 1),
            },
        });

        out.push_back({
            .id = "account-notifications-off", .name = "Turn off Start account notices",
            .summary = "No backup, storage or subscription nags on the Start user tile",
            .details = "Sets the DisableAccountNotifications user policy. Start stops showing account notices such as "
                       "backing up the PC, cloud storage limits, or Microsoft 365 and Xbox subscription reminders.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES | F_WIN11, .minBuild = 26100,
            .apply = { reg(CU, K_ACCOUNTNOTIF, "DisableAccountNotifications", 1) },
        });

        out.push_back({
            .id = "start-promos-off", .name = "Hide tips and app promos in Start",
            .summary = "Turn off recommendations for tips, shortcuts and new apps in Start",
            .details = "Sets Start_IrisRecommendations=0, the 'Show recommendations for tips, shortcuts, new apps, and "
                       "more' switch in Settings > Personalization > Start. Pinned apps and recent files are not affected.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::Community,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_EXPLORER | F_WIN11, .minBuild = 22621,
            .apply  = { reg(CU, EXP_ADVANCED, "Start_IrisRecommendations", 0) },
            .revert = { regDel(CU, EXP_ADVANCED, "Start_IrisRecommendations") },
        });

        out.push_back({
            .id = "start-web-recs-off", .name = "Hide website recommendations",
            .summary = "Remove personalized website suggestions from Start",
            .details = "Sets the HideRecommendedPersonalizedSites policy, which removes recommended websites from the "
                       "Recommended section of Start.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES | F_EXPLORER | F_WIN11, .minBuild = 22621,
            .apply = { reg(LM, K_POL_WINEXP, "HideRecommendedPersonalizedSites", 1) },
        });

        out.push_back({
            .id = "settings-tips-off", .name = "Turn off online tips in Settings",
            .summary = "Settings stops downloading tips and help content from Microsoft",
            .details = "Sets the AllowOnlineTips policy to 0, so the Settings app no longer contacts Microsoft content "
                       "services for tips and help. Settings pages themselves are unchanged.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(LM, POL_EXPLORER, "AllowOnlineTips", 0) },
        });

        out.push_back({
            .id = "web-search-off", .name = "Turn off web results in search",
            .summary = "Start search shows local results only, no Bing suggestions",
            .details = "Sets the DisableSearchBoxSuggestions user policy. On Windows 11 this removes Bing web results "
                       "and suggestions from Start search; it also stops File Explorer listing recent search entries.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::Community,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES | F_EXPLORER,
            .apply = { reg(CU, K_POL_WINEXP, "DisableSearchBoxSuggestions", 1) },
        });

        out.push_back({
            .id = "search-highlights-off", .name = "Turn off search highlights",
            .summary = "No trending topics or daily illustrations in search",
            .details = "Sets the 'Allow search highlights' policy to off (EnableDynamicContentInWSB=0). Search stops "
                       "showing trending content and special-day illustrations.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(LM, K_WSEARCH, "EnableDynamicContentInWSB", 0) },
        });

        out.push_back({
            .id = "cloud-search-off", .name = "Turn off cloud content search",
            .summary = "Search no longer looks into OneDrive, Outlook and other cloud content",
            .details = "Sets the AllowCloudSearch policy to 0. Search stops showing results from your Microsoft or work "
                       "account cloud content; local files, apps and settings are still found.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(LM, K_WSEARCH, "AllowCloudSearch", 0) },
        });

        out.push_back({
            .id = "search-location-off", .name = "Stop search using location",
            .summary = "Search results no longer use your location",
            .details = "Sets the AllowSearchToUseLocation policy to 0, so Windows Search cannot use your location for "
                       "location-aware results.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(LM, K_WSEARCH, "AllowSearchToUseLocation", 0) },
        });

        out.push_back({
            .id = "find-my-device-off", .name = "Turn off Find my device",
            .summary = "This PC stops reporting its location for Find my device",
            .details = "Sets the AllowFindMyDevice policy to 0 and locks the Settings switch off. You can no longer "
                       "locate this PC from your Microsoft account.",
            .warning = "You will not be able to locate this PC if it is lost or stolen.",
            .cat = Category::Privacy, .tier = Tier::Aggressive, .src = Source::Microsoft,
            .presets = P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(LM, K_FINDMY, "AllowFindMyDevice", 0) },
        });

        out.push_back({
            .id = "cloud-clipboard-off", .name = "Turn off clipboard sync",
            .summary = "Clipboard history is never synced to your other devices",
            .details = "Sets the AllowCrossDeviceClipboard policy to 0. Local clipboard history (Win+V) still works; only "
                       "syncing it through your Microsoft account is blocked.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(LM, K_POL_SYSTEM, "AllowCrossDeviceClipboard", 0) },
        });

        out.push_back({
            .id = "lockscreen-widgets-off", .name = "Hide widgets on the lock screen",
            .summary = "No weather, finance or news cards on the lock screen",
            .details = "Sets the Widgets policy DisableWidgetsOnLockScreen=1. The lock screen stops showing widget "
                       "content; the clock and notifications stay. X-Lite's AllowNewsAndInterests only covers the board.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES | F_WIN11, .minBuild = 26100,
            .apply = { reg(LM, K_DSH, "DisableWidgetsOnLockScreen", 1) },
        });

        out.push_back({
            .id = "edge-telemetry-off", .name = "Turn off Edge diagnostic data",
            .summary = "Edge stops sending usage and personalization data to Microsoft",
            .details = "Sets the Edge policies DiagnosticData=0 (no required or optional diagnostic data), "
                       "PersonalizationReportingEnabled=0 (browsing data is not used for ads and news) and "
                       "UserFeedbackAllowed=0 (no feedback tool). Edge shows 'managed by your organization'.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = {
                reg(LM, POL_EDGE, "DiagnosticData", 0),
                reg(LM, POL_EDGE, "PersonalizationReportingEnabled", 0),
                reg(LM, POL_EDGE, "UserFeedbackAllowed", 0),
            },
        });

        out.push_back({
            .id = "office-telemetry-off", .name = "Turn off Office diagnostic data",
            .summary = "Microsoft 365 apps send no client diagnostic data",
            .details = "Sets the Office policy SendTelemetry=3 (Neither), so Word, Excel, Outlook and the other "
                       "Microsoft 365 apps send neither required nor optional diagnostic data. Service data needed by "
                       "cloud features is still sent.",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(CU, K_OFF_TELEM, "SendTelemetry", 3) },
        });

        out.push_back({
            .id = "office-feedback-off", .name = "Turn off Office feedback",
            .summary = "No feedback button or in-app surveys in Microsoft 365 apps",
            .details = "Sets the Office policies that allow submitting feedback and receiving in-product surveys to off. "
                       "Applies to subscription Office (Microsoft 365 apps).",
            .cat = Category::Privacy, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = {
                reg(CU, K_OFF_FEEDBACK, "Enabled", 0),
                reg(CU, K_OFF_FEEDBACK, "SurveyEnabled", 0),
            },
        });

        out.push_back({
            .id = "office-optional-cx-off", .name = "Turn off Office optional services",
            .summary = "Disable optional connected experiences such as 3D Maps",
            .details = "Sets the Office policy ControllerConnectedServicesEnabled=2. Optional cloud features covered by "
                       "the Microsoft Services Agreement, such as 3D Maps in Excel and Insert Online Pictures, are turned off.",
            .cat = Category::Privacy, .tier = Tier::Aggressive, .src = Source::Microsoft,
            .presets = P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(CU, K_OFF_PRIVACY, "ControllerConnectedServicesEnabled", 2) },
        });

        out.push_back({
            .id = "office-content-cx-off", .name = "Turn off Office content analysis",
            .summary = "Office features that send document content to the cloud are disabled",
            .details = "Sets the Office policy UserContentDisabled=2. Features that analyze your content online, such as "
                       "PowerPoint Designer, Translator and Smart Lookup, are greyed out.",
            .cat = Category::Privacy, .tier = Tier::Aggressive, .src = Source::Microsoft,
            .presets = P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(CU, K_OFF_PRIVACY, "UserContentDisabled", 2) },
        });

        // =========================================================================================
        // Performance
        // =========================================================================================
        out.push_back({
            .id = "game-dvr-off", .name = "Turn off Game Bar recording",
            .summary = "Disable Windows game recording and broadcasting",
            .details = "Sets the AllowGameDVR policy to 0, so Game Bar capture (recording, game screenshots and "
                       "background recording) is off. It only gains speed if background recording was on; use another "
                       "recorder if you capture gameplay.",
            .cat = Category::Performance, .tier = Tier::Aggressive, .src = Source::Microsoft,
            .presets = P_PERFORMANCE, .flags = F_REVERT_DELETES | F_SIGNOUT,
            .apply = { reg(LM, K_GAMEDVR, "AllowGameDVR", 0) },
        });

        out.push_back({
            .id = "edge-background-off", .name = "Stop Edge running in background",
            .summary = "Turn off Edge startup boost and background mode",
            .details = "Sets StartupBoostEnabled=0 and BackgroundModeEnabled=0, so Edge no longer starts at sign-in or "
                       "keeps running after its last window closes. The first Edge window may open a little slower.",
            .cat = Category::Performance, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_PERFORMANCE, .flags = F_REVERT_DELETES,
            .apply = {
                reg(LM, POL_EDGE, "StartupBoostEnabled", 0),
                reg(LM, POL_EDGE, "BackgroundModeEnabled", 0),
            },
        });

        out.push_back({
            .id = "folder-discovery-off", .name = "Stop folder type detection",
            .summary = "Folders open as General items instead of Explorer guessing a layout",
            .details = "Sets FolderType=NotSpecified for all folders, so File Explorer starts every folder with the "
                       "General items template instead of picking a Pictures, Music or Videos layout from its contents. "
                       "Large folders such as Downloads usually open faster; the special layouts are no longer chosen automatically.",
            .cat = Category::Explorer, .tier = Tier::Recommended, .src = Source::Community,
            .presets = P_PERFORMANCE, .flags = F_EXPLORER,
            .apply  = { regSz(CU, K_BAGS_ALL, "FolderType", "NotSpecified") },
            .revert = { regDel(CU, K_BAGS_ALL, "FolderType") },
        });

        // =========================================================================================
        // Interface
        // =========================================================================================
        out.push_back({
            .id = "taskbar-end-task", .name = "Add End task to taskbar menu",
            .summary = "Right-click a taskbar app to force-close it",
            .details = "Sets TaskbarEndTask=1, the End task switch in Settings > System > For developers. Right-clicking "
                       "a taskbar app then offers End task, which closes it without opening Task Manager.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::Community,
            .flags = F_EXPLORER | F_WIN11, .minBuild = 22631,
            .apply  = { reg(CU, K_TASKBAR_DEV, "TaskbarEndTask", 1) },
            .revert = { regDel(CU, K_TASKBAR_DEV, "TaskbarEndTask") },
        });

        out.push_back({
            .id = "start-recommended-hide", .name = "Hide Recommended in Start",
            .summary = "Remove the Recommended (Recent) section from the Start menu",
            .details = "Sets the HideRecommendedSection policy for all users. Start shows only pinned and all apps; "
                       "it is honoured on Pro by the redesigned Start menu in current 24H2/25H2 updates.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::Microsoft,
            .flags = F_REVERT_DELETES | F_EXPLORER | F_WIN11, .minBuild = 26100,
            .apply = { reg(LM, K_POL_WINEXP, "HideRecommendedSection", 1) },
        });

        out.push_back({
            .id = "mouse-accel-off", .name = "Turn off mouse acceleration",
            .summary = "Disable Enhance pointer precision for 1:1 mouse movement",
            .details = "Sets MouseSpeed and both MouseThreshold values to 0, the same as unticking Enhance pointer "
                       "precision. Pointer travel then depends only on how far you move the mouse; touchpads are not affected.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::Community,
            .flags = F_SIGNOUT,
            .apply = {
                regSz(CU, K_MOUSE, "MouseSpeed", "0"),
                regSz(CU, K_MOUSE, "MouseThreshold1", "0"),
                regSz(CU, K_MOUSE, "MouseThreshold2", "0"),
            },
            .revert = {
                regSz(CU, K_MOUSE, "MouseSpeed", "1"),
                regSz(CU, K_MOUSE, "MouseThreshold1", "6"),
                regSz(CU, K_MOUSE, "MouseThreshold2", "10"),
            },
        });

        out.push_back({
            .id = "sticky-keys-hotkey-off", .name = "Turn off Sticky Keys shortcut",
            .summary = "Pressing Shift five times no longer opens the Sticky Keys prompt",
            .details = "Sets the Sticky Keys Flags to 506, which turns off only the keyboard shortcut. Sticky Keys can "
                       "still be turned on in Settings > Accessibility > Keyboard.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::Community,
            .flags = F_SIGNOUT,
            .apply  = { regSz(CU, K_STICKYKEYS, "Flags", "506") },
            .revert = { regSz(CU, K_STICKYKEYS, "Flags", "510") },
        });

        // =========================================================================================
        // Explorer
        // =========================================================================================
        out.push_back({
            .id = "explorer-recent-off", .name = "Hide recent files in Explorer",
            .summary = "Home stops listing recent files, frequent folders and Office.com files",
            .details = "Sets ShowRecent=0, ShowFrequent=0 and ShowCloudFilesInQuickAccess=0, the privacy boxes in "
                       "Folder Options. Explorer Home no longer lists recently used files, frequent folders or "
                       "Office.com files; pinned folders stay.",
            .cat = Category::Explorer, .tier = Tier::Recommended, .src = Source::Community,
            .presets = P_PRIVACY, .flags = F_EXPLORER,
            .apply = {
                reg(CU, K_EXPLORER, "ShowRecent", 0),
                reg(CU, K_EXPLORER, "ShowFrequent", 0),
                reg(CU, K_EXPLORER, "ShowCloudFilesInQuickAccess", 0),
            },
            .revert = {
                regDel(CU, K_EXPLORER, "ShowRecent"),
                regDel(CU, K_EXPLORER, "ShowFrequent"),
                regDel(CU, K_EXPLORER, "ShowCloudFilesInQuickAccess"),
            },
        });

        out.push_back({
            .id = "explorer-gallery-hide", .name = "Hide Gallery in Explorer",
            .summary = "Remove Gallery from the File Explorer navigation pane",
            .details = "Adds a per-user override (System.IsPinnedToNameSpaceTree=0) for the Gallery folder. Gallery "
                       "leaves the navigation pane; revert deletes the override.",
            .cat = Category::Explorer, .tier = Tier::Recommended, .src = Source::Community,
            .flags = F_EXPLORER | F_WIN11, .minBuild = 22621,
            .apply  = { reg(CU, K_CLSID_GALLERY, "System.IsPinnedToNameSpaceTree", 0) },
            .revert = { regDelKey(CU, K_CLSID_GALLERY) },
        });

        out.push_back({
            .id = "explorer-home-hide", .name = "Hide Home in Explorer",
            .summary = "Remove Home from the File Explorer navigation pane",
            .details = "Adds a per-user override (System.IsPinnedToNameSpaceTree=0) for the Home folder. Pair it with "
                       "opening Explorer to This PC, which X-Lite already does; revert deletes the override.",
            .cat = Category::Explorer, .tier = Tier::Recommended, .src = Source::Community,
            .flags = F_EXPLORER | F_WIN11, .minBuild = 22621,
            .apply  = { reg(CU, K_CLSID_HOME, "System.IsPinnedToNameSpaceTree", 0) },
            .revert = { regDelKey(CU, K_CLSID_HOME) },
        });

        // Classic context menu ({86ca1aa0-...}\InprocServer32 override) deliberately left out: the
        // November 2026 cumulative update (KB5132061) ships a redesigned menu that ignores it.

        // =========================================================================================
        // Apps
        // =========================================================================================
        out.push_back({
            .id = "edge-promos-off", .name = "Turn off Edge promotions",
            .summary = "No first-run wizard, feature pop-ups or Rewards in Edge",
            .details = "Sets HideFirstRunExperience=1, ShowRecommendationsEnabled=0 and ShowMicrosoftRewards=0. Edge "
                       "skips first-run setup; the pop-up and Rewards settings do not apply to profiles signed in with "
                       "a personal Microsoft account.",
            .cat = Category::Apps, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_ESSENTIALS | P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = {
                reg(LM, POL_EDGE, "HideFirstRunExperience", 1),
                reg(LM, POL_EDGE, "ShowRecommendationsEnabled", 0),
                reg(LM, POL_EDGE, "ShowMicrosoftRewards", 0),
            },
        });

        out.push_back({
            .id = "edge-shopping-off", .name = "Turn off Edge shopping",
            .summary = "No coupon, cashback or price comparison pop-ups in Edge",
            .details = "Sets EdgeShoppingAssistantEnabled=0, so Edge stops looking up coupons, price history and "
                       "price comparisons on shopping sites. Not applied to personal Microsoft account profiles.",
            .cat = Category::Apps, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(LM, POL_EDGE, "EdgeShoppingAssistantEnabled", 0) },
        });

        out.push_back({
            .id = "edge-newtab-content-off", .name = "Remove news from Edge new tab",
            .summary = "The Edge new tab page shows no Microsoft news feed",
            .details = "Sets NewTabPageContentEnabled=0, which forces new tab content to Off. Not applied to personal "
                       "Microsoft account profiles.",
            .cat = Category::Apps, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(LM, POL_EDGE, "NewTabPageContentEnabled", 0) },
        });

        out.push_back({
            .id = "onedrive-block", .name = "Block OneDrive file sync",
            .summary = "Prevent OneDrive from syncing files on this PC",
            .details = "Sets the policy 'Prevent the usage of OneDrive for file storage' (DisableFileSyncNGSC=1). "
                       "OneDrive cannot sync and leaves File Explorer; files already in the cloud stay there.",
            .warning = "Online-only OneDrive files cannot be opened on this PC until you revert.",
            .cat = Category::Apps, .tier = Tier::Aggressive, .src = Source::Microsoft,
            .flags = F_REVERT_DELETES | F_SIGNOUT,
            .apply = { reg(LM, K_ONEDRIVE, "DisableFileSyncNGSC", 1) },
        });

        out.push_back({
            .id = "linkedin-app-remove", .name = "Remove LinkedIn app",
            .summary = "Uninstall the LinkedIn app Windows pushes as a promoted app",
            .details = "Removes the 7EE7776C.LinkedInforWindows package if it was installed through Start promotions "
                       "or by the PC maker. Nothing happens if it is not installed.",
            .warning = "One-way: reinstall LinkedIn from the Microsoft Store if you need it.",
            .cat = Category::Apps, .tier = Tier::Destructive, .src = Source::Community,
            .flags = F_WIN11, .minBuild = 22000,
            .apply = { appx("7EE7776C.LinkedInforWindows") },
        });

        // =========================================================================================
        // Windows 10 taskbar
        // =========================================================================================
        out.push_back({
            .id = "news-and-interests-off", .name = "Hide News and interests",
            .summary = "Hides the weather and news feed from the Windows 10 taskbar",
            .details = "Sets the current user's News and interests taskbar mode to Off. Revert returns control to the taskbar menu.",
            .cat = Category::Interface, .tier = Tier::Recommended, .src = Source::Community,
            .presets = P_LOOK, .flags = F_TOOLKIT | F_REVERT_DELETES | F_EXPLORER, .minBuild = 19041, .maxBuild = 19045,
            .apply = { reg(CU, R"(SOFTWARE\Microsoft\Windows\CurrentVersion\Feeds)", "ShellFeedsTaskbarViewMode", 2) },
        });

        // =========================================================================================
        // Updates
        // =========================================================================================
        out.push_back({
            .id = "delivery-p2p-off", .name = "Turn off update sharing (P2P)",
            .summary = "Updates download from Microsoft only, never from or to other PCs",
            .details = "Sets the Delivery Optimization policy DODownloadMode=0 (HTTP only), which turns off peer-to-peer "
                       "sharing but keeps normal downloads. Microsoft recommends 0 over the deprecated Bypass mode 100.",
            .cat = Category::Updates, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_ESSENTIALS | P_PRIVACY | P_PERFORMANCE, .flags = F_REVERT_DELETES,
            .apply = { reg(LM, K_DELIVERYOPT, "DODownloadMode", 0) },
        });

        out.push_back({
            .id = "driver-updates-off", .name = "Exclude drivers from updates",
            .summary = "Windows Update stops installing hardware drivers",
            .details = "Sets the ExcludeWUDriversInQualityUpdate policy. Windows Update no longer replaces drivers you "
                       "installed; new hardware may need drivers from the maker's website.",
            .warning = "Driver fixes shipped through Windows Update must then be installed by hand.",
            .cat = Category::Updates, .tier = Tier::Aggressive, .src = Source::Microsoft,
            .flags = F_REVERT_DELETES,
            .apply = { reg(LM, POL_WU, "ExcludeWUDriversInQualityUpdate", 1) },
        });

        // =========================================================================================
        // Security / System
        // =========================================================================================
        out.push_back({
            .id = "remote-assistance-off", .name = "Turn off Remote Assistance",
            .summary = "Block Remote Assistance invitations to this PC",
            .details = "Sets the 'Configure Solicited Remote Assistance' policy to off (fAllowToGetHelp=0). Legacy "
                       "Remote Assistance (msra.exe) cannot be used to reach this PC; Quick Assist is not affected.",
            .cat = Category::Security, .tier = Tier::Recommended, .src = Source::Microsoft,
            .presets = P_PRIVACY, .flags = F_REVERT_DELETES,
            .apply = { reg(LM, K_TERMSRV, "fAllowToGetHelp", 0) },
        });

        out.push_back({
            .id = "long-paths-on", .name = "Enable long file paths",
            .summary = "Let apps use file paths longer than 260 characters",
            .details = "Sets LongPathsEnabled=1, the 'Enable Win32 long paths' setting. Apps that declare long path "
                       "support (PowerShell 7, Git, many developer tools) can then work in deep folders; others are unaffected.",
            .cat = Category::System, .tier = Tier::Recommended, .src = Source::Microsoft,
            .apply  = { reg(LM, K_FILESYSTEM, "LongPathsEnabled", 1) },
            .revert = { reg(LM, K_FILESYSTEM, "LongPathsEnabled", 0) },
        });
    }
}
