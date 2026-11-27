#include "window.h"
#include "gfx.h"
#include "util.h"

#include <dwmapi.h>
#include <shlobj.h>
#include <windowsx.h>

#include "imgui_internal.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include "imgui_freetype.h"
#include <ft2build.h>
#include FT_FREETYPE_H

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
LRESULT CALLBACK AppWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

struct AppWindow::Impl
{
    IDXGISwapChain1*        sc = nullptr;
    ID3D11RenderTargetView* rtv = nullptr;
    ID3D11Texture2D*        offTex = nullptr;
    int                     bufW = 0, bufH = 0;
    bool                    maxPressed = false;
    bool                    inSizeMove = false;
};

static AppWindow* g_main = nullptr;
static std::vector<uint8_t> g_font[7];

AppWindow* AppWindow::Main() { return g_main; }

// ---------------------------------------------------------------------------------------------
// Fonts: everything comes from C:\Windows\Fonts (present on Windows 10 and 11, including X-Lite images).
static int NamedInstance(const std::vector<uint8_t>& data, const char* style)
{
    if (data.empty()) return 0;
    FT_Library lib = nullptr;
    if (FT_Init_FreeType(&lib)) return 0;
    int found = 0;
    FT_Face face = nullptr;
    if (!FT_New_Memory_Face(lib, data.data(), (FT_Long)data.size(), 0, &face))
    {
        const int n = (int)(face->style_flags >> 16);
        FT_Done_Face(face);
        for (int i = 1; i <= n && !found; i++)
        {
            FT_Face f = nullptr;
            if (!FT_New_Memory_Face(lib, data.data(), (FT_Long)data.size(), (FT_Long)i << 16, &f))
            {
                if (f->style_name && _stricmp(f->style_name, style) == 0) found = i;
                FT_Done_Face(f);
            }
        }
    }
    FT_Done_FreeType(lib);
    return found;
}

static ImFont* AddFont(ImFontAtlas* atlas, std::vector<uint8_t>& data, const char* name, int instance = 0, float mult = 1.0f)
{
    if (data.empty()) return nullptr;
    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = false;
    cfg.PixelSnapH = true;
    cfg.RasterizerMultiply = mult;
    cfg.FontNo = (unsigned int)instance << 16;
    cfg.FontLoaderFlags = ImGuiFreeTypeLoaderFlags_LightHinting;
    snprintf(cfg.Name, sizeof(cfg.Name), "%s", name);
    return atlas->AddFontFromMemoryTTF(data.data(), (int)data.size(), 16.0f, &cfg);
}

void AppWindow::LoadFonts()
{
    std::wstring dir = L"C:\\Windows\\Fonts";
    wchar_t* fd = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Fonts, 0, nullptr, &fd)) && fd) { dir = fd; CoTaskMemFree(fd); }
    if (g_font[0].empty())
    {
        xo::ReadFileBytes(dir + L"\\segoeui.ttf", g_font[0]);
        xo::ReadFileBytes(dir + L"\\seguisb.ttf", g_font[1]);
        xo::ReadFileBytes(dir + L"\\bahnschrift.ttf", g_font[2]);
        xo::ReadFileBytes(dir + L"\\consola.ttf", g_font[3]);
        if (!xo::ReadFileBytes(dir + L"\\SegoeIcons.ttf", g_font[4]))
            xo::ReadFileBytes(dir + L"\\segmdl2.ttf", g_font[4]);
    }
    ImGuiIO& io = ImGui::GetIO();
    fonts.body = AddFont(io.Fonts, g_font[0], "Segoe UI");
    if (!fonts.body) fonts.body = io.Fonts->AddFontDefault();
    fonts.semi = AddFont(io.Fonts, g_font[1], "Segoe UI Semibold");
    const int semi = NamedInstance(g_font[2], "SemiBold");
    const int bold = NamedInstance(g_font[2], "Bold");
    const int reg = NamedInstance(g_font[2], "Regular");
    fonts.display = AddFont(io.Fonts, g_font[2], "Bahnschrift", reg);
    fonts.displaySemi = AddFont(io.Fonts, g_font[2], "Bahnschrift SemiBold", semi);
    fonts.displayBold = AddFont(io.Fonts, g_font[2], "Bahnschrift Bold", bold);
    fonts.mono = AddFont(io.Fonts, g_font[3], "Consolas");
    fonts.icons = AddFont(io.Fonts, g_font[4], "Icons");
    if (!fonts.semi) fonts.semi = fonts.body;
    if (!fonts.display) fonts.display = fonts.semi;
    if (!fonts.displaySemi) fonts.displaySemi = fonts.display;
    if (!fonts.displayBold) fonts.displayBold = fonts.displaySemi;
    if (!fonts.mono) fonts.mono = fonts.body;
}

// ---------------------------------------------------------------------------------------------
bool AppWindow::Create(const wchar_t* title, int width, int height, bool offscreenMode, float forcedDpi)
{
    offscreen = offscreenMode;
    impl = new Impl();
    g_main = this;
    HINSTANCE inst = GetModuleHandleW(nullptr);

    WNDCLASSEXW wc{ sizeof(wc) };
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = AppWndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.hIconSm = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    wc.hbrBackground = CreateSolidBrush(RGB(12, 13, 15));
    wc.lpszClassName = L"XOMainWindow";
    RegisterClassExW(&wc);

    // Size in DIPs -> pixels for the monitor the window opens on.
    UINT sysDpi = GetDpiForSystem();
    float scale = forcedDpi > 0 ? forcedDpi : (float)sysDpi / 96.0f;
    int pw = (int)(width * scale), ph = (int)(height * scale);
    int x = CW_USEDEFAULT, y = CW_USEDEFAULT;
    if (!offscreen)
    {
        RECT work{};
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
        if (pw > work.right - work.left) pw = work.right - work.left;
        if (ph > work.bottom - work.top) ph = work.bottom - work.top;
        x = work.left + (work.right - work.left - pw) / 2;
        y = work.top + (work.bottom - work.top - ph) / 2;
    }
    else { x = 0; y = 0; }

    DWORD style = offscreen ? WS_POPUP : WS_OVERLAPPEDWINDOW;
    hwnd = CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, title, style, x, y, pw, ph, nullptr, nullptr, inst, this);
    if (!hwnd) return false;
    dpi = forcedDpi > 0 ? forcedDpi : (float)GetDpiForWindow(hwnd) / 96.0f;
    RECT rc; GetClientRect(hwnd, &rc);
    w = rc.right; h = rc.bottom;
    if (offscreen) { w = pw; h = ph; }

    if (!offscreen)
    {
        // Dark native frame bits (resize shadow, Alt-Tab thumbnail border) + rounded corners on Windows 11.
        BOOL dark = TRUE;
        DwmSetWindowAttribute(hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof(dark));
        int corner = 2 /*DWMWCP_ROUND*/;
        DwmSetWindowAttribute(hwnd, 33 /*DWMWA_WINDOW_CORNER_PREFERENCE*/, &corner, sizeof(corner));
        MARGINS m{ 0, 0, 1, 0 };
        DwmExtendFrameIntoClientArea(hwnd, &m);
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        GetClientRect(hwnd, &rc);
        w = rc.right; h = rc.bottom;
    }

    if (!CreateTargets()) return false;

    IMGUI_CHECKVERSION();
    ctx = ImGui::CreateContext();
    ImGui::SetCurrentContext(ctx);
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    LoadFonts();
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(gfx::device, gfx::context);
    return true;
}

bool AppWindow::CreateTargets()
{
    ReleaseTargets();
    if (offscreen)
    {
        D3D11_TEXTURE2D_DESC d{};
        d.Width = (UINT)w; d.Height = (UINT)h; d.MipLevels = 1; d.ArraySize = 1;
        d.Format = DXGI_FORMAT_B8G8R8A8_UNORM; d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_RENDER_TARGET;
        if (FAILED(gfx::device->CreateTexture2D(&d, nullptr, &impl->offTex))) return false;
        if (FAILED(gfx::device->CreateRenderTargetView(impl->offTex, nullptr, &impl->rtv))) return false;
        impl->bufW = w; impl->bufH = h;
        return true;
    }
    if (!impl->sc)
    {
        DXGI_SWAP_CHAIN_DESC1 sd{};
        sd.Width = (UINT)(w > 0 ? w : 1); sd.Height = (UINT)(h > 0 ? h : 1);
        sd.Format = DXGI_FORMAT_B8G8R8A8_UNORM; sd.SampleDesc.Count = 1;
        sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; sd.BufferCount = 2;
        sd.Scaling = DXGI_SCALING_NONE; sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        sd.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
        if (FAILED(gfx::factory->CreateSwapChainForHwnd(gfx::device, hwnd, &sd, nullptr, nullptr, &impl->sc)))
        {
            sd.Scaling = DXGI_SCALING_STRETCH;
            if (FAILED(gfx::factory->CreateSwapChainForHwnd(gfx::device, hwnd, &sd, nullptr, nullptr, &impl->sc))) return false;
        }
        gfx::factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
        impl->bufW = (int)sd.Width; impl->bufH = (int)sd.Height;
    }
    else if (w > 0 && h > 0 && (w != impl->bufW || h != impl->bufH))
    {
        if (FAILED(impl->sc->ResizeBuffers(0, (UINT)w, (UINT)h, DXGI_FORMAT_UNKNOWN, 0))) return false;
        impl->bufW = w; impl->bufH = h;
    }
    ID3D11Texture2D* back = nullptr;
    if (FAILED(impl->sc->GetBuffer(0, IID_PPV_ARGS(&back)))) return false;
    HRESULT hr = gfx::device->CreateRenderTargetView(back, nullptr, &impl->rtv);
    back->Release();
    return SUCCEEDED(hr);
}

void AppWindow::ReleaseTargets()
{
    if (impl->rtv) { impl->rtv->Release(); impl->rtv = nullptr; }
    if (impl->offTex) { impl->offTex->Release(); impl->offTex = nullptr; }
}

void AppWindow::Destroy()
{
    if (ctx)
    {
        ImGui::SetCurrentContext(ctx);
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext(ctx);
        ctx = nullptr;
    }
    if (impl)
    {
        ReleaseTargets();
        if (impl->sc) impl->sc->Release();
        delete impl; impl = nullptr;
    }
    if (hwnd) { SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0); DestroyWindow(hwnd); hwnd = nullptr; }
}

void AppWindow::Show(int showCmd)
{
    if (offscreen || !hwnd) return;
    ShowWindow(hwnd, showCmd);
    UpdateWindow(hwnd);
    RequestFrames(4);
}

bool AppWindow::Maximized() const { return hwnd && !offscreen && IsZoomed(hwnd); }
void AppWindow::Minimize() { if (!offscreen) ShowWindow(hwnd, SW_MINIMIZE); }
void AppWindow::ToggleMaximize() { if (!offscreen) ShowWindow(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE); }
void AppWindow::Close() { if (hwnd) PostMessageW(hwnd, WM_CLOSE, 0, 0); }
void AppWindow::SetTitle(const wchar_t* title) { if (hwnd) SetWindowTextW(hwnd, title); }

bool AppWindow::Render()
{
    if (!impl || !ctx) return false;
    if (!offscreen && (w <= 0 || h <= 0 || IsIconic(hwnd))) { frames = 0; return false; }
    if (!impl->rtv || (!offscreen && (w != impl->bufW || h != impl->bufH)))
        if (!CreateTargets()) return false;

    ImGui::SetCurrentContext(ctx);
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    if (offscreen) ImGui::GetIO().DisplaySize = ImVec2((float)w, (float)h);
    ImGui::NewFrame();
    if (ctx->InputEventsQueue.Size > 0) RequestFrames(3);
    noDrag.clear();
    if (onDraw) onDraw();
    ImGui::Render();

    const float clear[4] = { 12 / 255.0f, 13 / 255.0f, 15 / 255.0f, 1.0f };
    gfx::context->OMSetRenderTargets(1, &impl->rtv, nullptr);
    gfx::context->ClearRenderTargetView(impl->rtv, clear);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

    if (!captureNext.empty())
    {
        ID3D11Texture2D* tex = impl->offTex;
        bool release = false;
        if (!tex && impl->sc && SUCCEEDED(impl->sc->GetBuffer(0, IID_PPV_ARGS(&tex)))) release = true;
        if (tex) gfx::SavePng(tex, w, h, captureNext.c_str());
        if (release) tex->Release();
        captureNext.clear();
    }
    if (impl->sc) impl->sc->Present(impl->inSizeMove ? 0 : 1, 0);
    if (frames > 0) frames--;
    return true;
}

// ---------------------------------------------------------------------------------------------
static bool InRect(const RECT& r, POINT p) { return p.x >= r.left && p.x < r.right && p.y >= r.top && p.y < r.bottom; }

LRESULT CALLBACK AppWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_NCCREATE)
    {
        auto cs = (CREATESTRUCTW*)lp;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    AppWindow* s = (AppWindow*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (!s) return DefWindowProcW(hwnd, msg, wp, lp);

    if (s->ctx)
    {
        ImGui::SetCurrentContext(s->ctx);
        if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp)) return 1;
    }

    switch (msg)
    {
    case WM_NCCALCSIZE:
        if (wp && !s->offscreen)
        {
            // Drop the standard caption/border: the whole window is client area we draw ourselves.
            if (IsZoomed(hwnd))
            {
                auto* p = (NCCALCSIZE_PARAMS*)lp;
                const UINT d = GetDpiForWindow(hwnd);
                const int fx = GetSystemMetricsForDpi(SM_CXFRAME, d) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, d);
                const int fy = GetSystemMetricsForDpi(SM_CYFRAME, d) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, d);
                p->rgrc[0].left += fx; p->rgrc[0].right -= fx;
                p->rgrc[0].top += fy; p->rgrc[0].bottom -= fy;
            }
            return 0;
        }
        break;
    case WM_NCHITTEST:
    {
        if (s->offscreen) return HTCLIENT;
        POINT pt{ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        ScreenToClient(hwnd, &pt);
        RECT rc; GetClientRect(hwnd, &rc);
        if (!IsZoomed(hwnd))
        {
            const int b = (int)(6 * s->dpi);
            const bool L = pt.x < b, R = pt.x >= rc.right - b, T = pt.y < b, B = pt.y >= rc.bottom - b;
            if (T && L) return HTTOPLEFT;
            if (T && R) return HTTOPRIGHT;
            if (B && L) return HTBOTTOMLEFT;
            if (B && R) return HTBOTTOMRIGHT;
            if (L) return HTLEFT;
            if (R) return HTRIGHT;
            if (T) return HTTOP;
            if (B) return HTBOTTOM;
        }
        if (pt.y < (LONG)s->titleH)
        {
            if (InRect(s->maxBtn, pt)) return HTMAXBUTTON;
            for (const RECT& r : s->noDrag) if (InRect(r, pt)) return HTCLIENT;
            return HTCAPTION;
        }
        return HTCLIENT;
    }
    case WM_NCLBUTTONDOWN:
        if (wp == HTMAXBUTTON) { s->impl->maxPressed = true; s->RequestFrames(3); return 0; }
        break;
    case WM_NCLBUTTONUP:
        if (wp == HTMAXBUTTON)
        {
            if (s->impl->maxPressed) s->ToggleMaximize();
            s->impl->maxPressed = false;
            return 0;
        }
        break;
    case WM_NCMOUSEMOVE:
    {
        TRACKMOUSEEVENT t{ sizeof(t), TME_LEAVE | TME_NONCLIENT, hwnd, 0 };
        TrackMouseEvent(&t);
        if (wp != HTMAXBUTTON) s->impl->maxPressed = false;
        s->RequestFrames(3);
        break;
    }
    case WM_GETMINMAXINFO:
    {
        auto* mm = (MINMAXINFO*)lp;
        mm->ptMinTrackSize.x = (LONG)(960 * s->dpi);
        mm->ptMinTrackSize.y = (LONG)(620 * s->dpi);
        return 0;
    }
    case WM_ENTERSIZEMOVE: s->impl->inSizeMove = true; break;
    case WM_EXITSIZEMOVE: s->impl->inSizeMove = false; s->RequestFrames(3); break;
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED && !s->offscreen)
        {
            s->w = (int)LOWORD(lp); s->h = (int)HIWORD(lp);
            s->RequestFrames(3);
            if (s->impl->inSizeMove || wp == SIZE_MAXIMIZED || wp == SIZE_RESTORED) s->Render();   // live resize
        }
        return 0;
    case WM_DPICHANGED:
    {
        s->dpi = (float)HIWORD(wp) / 96.0f;
        const RECT* r = (const RECT*)lp;
        SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        s->RequestFrames(4);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        ValidateRect(hwnd, nullptr);
        s->RequestFrames(2);
        return 0;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    case WM_SETTINGCHANGE:
    case WM_DISPLAYCHANGE:
    case WM_ACTIVATE:
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        s->RequestFrames(3);
        break;
    default:
        if ((msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST) || (msg >= WM_KEYFIRST && msg <= WM_KEYLAST) ||
            msg == WM_MOUSELEAVE || msg == WM_NCMOUSELEAVE || msg == WM_CHAR)
            s->RequestFrames(3);
        if (msg >= WM_APP && msg < WM_APP + 16) { s->RequestFrames(3); return 0; }
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
