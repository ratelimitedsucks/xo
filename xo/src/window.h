// XO — the app window: custom-chrome Win32 window (keeps native snap, shadow, animations),
// D3D11 flip-model swap chain, one Dear ImGui context, fonts. Can also render off-screen into a
// texture from a window that is never shown (screenshots / automated visual checks).
#pragma once
#include <windows.h>
#include <functional>
#include <string>
#include <vector>
#include "imgui.h"

struct Fonts
{
    ImFont* body = nullptr;         // Segoe UI
    ImFont* semi = nullptr;         // Segoe UI Semibold
    ImFont* display = nullptr;      // Bahnschrift Regular
    ImFont* displaySemi = nullptr;  // Bahnschrift SemiBold
    ImFont* displayBold = nullptr;  // Bahnschrift Bold
    ImFont* mono = nullptr;         // Consolas
    ImFont* icons = nullptr;        // Segoe Fluent Icons / MDL2 Assets
};

class AppWindow
{
public:
    HWND          hwnd = nullptr;
    ImGuiContext* ctx = nullptr;
    Fonts         fonts;
    float         dpi = 1.0f;
    int           w = 0, h = 0;
    bool          offscreen = false;
    int           frames = 0;
    std::wstring  captureNext;

    // Chrome, refreshed by the UI every frame (client pixels)
    float              titleH = 0;
    std::vector<RECT>  noDrag;          // interactive rects inside the title bar
    RECT               maxBtn{};        // maximize button (Windows 11 snap-layout flyout)

    std::function<void()> onDraw;       // inside the ImGui frame
    std::function<void()> onIdleTick;   // called by the message loop between frames

    bool Create(const wchar_t* title, int width, int height, bool offscreenMode, float forcedDpi = 0.0f);
    void Destroy();
    void Show(int showCmd);
    bool Render();
    void RequestFrames(int n = 3) { if (frames < n) frames = n; }
    bool Maximized() const;
    void Minimize();
    void ToggleMaximize();
    void Close();
    void SetTitle(const wchar_t* title);

    static AppWindow* Main();

private:
    struct Impl;
    Impl* impl = nullptr;
    friend LRESULT CALLBACK AppWndProc(HWND, UINT, WPARAM, LPARAM);
    bool CreateTargets();
    void ReleaseTargets();
    void LoadFonts();
};
