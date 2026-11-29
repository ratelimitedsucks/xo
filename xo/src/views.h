// XO — views. Every view draws into the rectangle it is given (screen pixels).
#pragma once
#include "imgui.h"
#include "state.h"
#include "startup.h"
#include <functional>
#include <string>
#include <vector>

class AppWindow;

namespace views
{
    void DrawFrame(AppWindow& w);                 // the whole window, every frame
    void DrawStartup(AppWindow& w, xo::StartupState state, float elapsed, xo::Startup* startup);

    void Overview(ImVec2 a, ImVec2 b);
    void CategoryPage(ImVec2 a, ImVec2 b);
    void SearchPage(ImVec2 a, ImVec2 b);
    void DebloatPage(ImVec2 a, ImVec2 b);
    void Toolkit(ImVec2 a, ImVec2 b);
    void Preview(ImVec2 a, ImVec2 b);
    void ReleasePreview();
    void Activity(ImVec2 a, ImVec2 b);
    void SettingsPage(ImVec2 a, ImVec2 b);
    void BenchPage(ImVec2 a, ImVec2 b);
    void LookPage(ImVec2 a, ImVec2 b);
    void LookConsent(ImVec2 a, ImVec2 b);
    void Dialogs(ImVec2 a, ImVec2 b);             // modal layer (own ImGui window)

    // Shared pieces
    // Draws a list of rows (indices into g_app.rows) inside a scroll region. groupHeaders: insert category captions.
    void TweakList(const char* id, const std::vector<int>& rows, ImVec2 a, ImVec2 b, float topPad, bool groupHeaders,
                   const std::function<float(ImVec2, float)>& header = nullptr);
    void StateBadge(ImDrawList* dl, ImVec2 rightCenter, const xo::Row& r, bool showLabel = true);   // right-aligned
    ImU32 TierColor(xo::Tier t);
    ImU32 StateColor(xo::State s);
    float PageTitle(ImDrawList* dl, ImVec2 pos, const char* kicker, const char* title, const char* blurb, float width);

    bool  RestartAsAdmin();                       // relaunch elevated carrying the pending changes; true if launched
    void  OpenFolder(const std::wstring& dir);
    void  Navigate(xo::View v, xo::Category c = xo::Category::Privacy);
}
