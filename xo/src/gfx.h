// XO — shared Direct3D 11 device and texture helpers.
#pragma once
#include "imgui.h"
#include <d3d11.h>
#include <dxgi1_2.h>
#include <cstdint>

struct Texture
{
    ID3D11ShaderResourceView* srv = nullptr;
    int w = 0, h = 0;
    ImTextureRef Ref() const { return ImTextureRef((ImTextureID)(intptr_t)srv); }
    explicit operator bool() const { return srv != nullptr; }
    void Release();
};

namespace gfx
{
    extern ID3D11Device*        device;
    extern ID3D11DeviceContext* context;
    extern IDXGIFactory2*       factory;

    bool    Init();
    void    Shutdown();
    Texture CreateTexture(const uint32_t* rgba, int w, int h);       // straight-alpha RGBA8
    Texture LoadImage(const wchar_t* path);                            // via WIC; empty on failure
    Texture LoadImageResource(int id);
    Texture CaptureDisplay(HMONITOR monitor);
    bool    SavePng(ID3D11Texture2D* tex, int w, int h, const wchar_t* path);   // opaque BGRA8 texture -> PNG
    bool    SavePixelsPng(const uint8_t* bgra, int w, int h, int stride, const wchar_t* path);
}
