#include "gfx.h"
#include <windows.h>
#include <wincodec.h>
#include <vector>

namespace gfx
{
    ID3D11Device*        device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    IDXGIFactory2*       factory = nullptr;

    bool Init()
    {
        const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
        D3D_FEATURE_LEVEL got;
        UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
        HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels, 3, D3D11_SDK_VERSION, &device, &got, &context);
        if (FAILED(hr)) // no GPU / remote session / VM: software rasterizer
            hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, levels, 3, D3D11_SDK_VERSION, &device, &got, &context);
        if (FAILED(hr)) return false;

        IDXGIDevice* dxgiDev = nullptr;
        if (SUCCEEDED(device->QueryInterface(IID_PPV_ARGS(&dxgiDev))))
        {
            IDXGIAdapter* adapter = nullptr;
            if (SUCCEEDED(dxgiDev->GetAdapter(&adapter)))
            {
                adapter->GetParent(IID_PPV_ARGS(&factory));
                adapter->Release();
            }
            dxgiDev->Release();
        }
        return factory != nullptr;
    }

    void Shutdown()
    {
        if (factory) { factory->Release(); factory = nullptr; }
        if (context) { context->Release(); context = nullptr; }
        if (device) { device->Release(); device = nullptr; }
    }

    Texture CreateTexture(const uint32_t* rgba, int w, int h)
    {
        Texture t;
        if (!device || w <= 0 || h <= 0) return t;
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = (UINT)w; desc.Height = (UINT)h; desc.MipLevels = 1; desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DEFAULT; desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA sub{ rgba, (UINT)w * 4, 0 };
        ID3D11Texture2D* tex = nullptr;
        if (FAILED(device->CreateTexture2D(&desc, &sub, &tex))) return t;
        device->CreateShaderResourceView(tex, nullptr, &t.srv);
        tex->Release();
        t.w = w; t.h = h;
        return t;
    }

    static Texture DecodeImage(IWICImagingFactory* wic, IWICBitmapDecoder* dec)
    {
        Texture t;
        IWICBitmapFrameDecode* frame = nullptr; IWICFormatConverter* conv = nullptr;
        if (SUCCEEDED(dec->GetFrame(0, &frame)) && SUCCEEDED(wic->CreateFormatConverter(&conv)) &&
            SUCCEEDED(conv->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)))
        {
            UINT w = 0, h = 0;
            conv->GetSize(&w, &h);
            if (w > 0 && h > 0 && w <= 8192 && h <= 8192)
            {
                std::vector<uint32_t> px((size_t)w * h);
                if (SUCCEEDED(conv->CopyPixels(nullptr, w * 4, (UINT)(px.size() * 4), (BYTE*)px.data())))
                    t = CreateTexture(px.data(), (int)w, (int)h);
            }
        }
        if (conv) conv->Release();
        if (frame) frame->Release();
        return t;
    }

    Texture LoadImage(const wchar_t* path)
    {
        Texture t;
        IWICImagingFactory* wic = nullptr;
        if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))) return t;
        IWICBitmapDecoder* dec = nullptr;
        if (SUCCEEDED(wic->CreateDecoderFromFilename(path, nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)))
        {
            t = DecodeImage(wic, dec);
            dec->Release();
        }
        wic->Release();
        return t;
    }

    Texture LoadImageResource(int id)
    {
        const HMODULE module = GetModuleHandleW(nullptr);
        const HRSRC image = FindResourceW(module, MAKEINTRESOURCEW(id), RT_RCDATA);
        if (!image) return {};
        const HGLOBAL data = LoadResource(module, image);
        auto* bytes = static_cast<BYTE*>(LockResource(data));
        if (!bytes) return {};

        Texture t;
        IWICImagingFactory* wic = nullptr;
        if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))) return t;
        IWICStream* stream = nullptr;
        IWICBitmapDecoder* dec = nullptr;
        if (SUCCEEDED(wic->CreateStream(&stream)) &&
            SUCCEEDED(stream->InitializeFromMemory(bytes, SizeofResource(module, image))) &&
            SUCCEEDED(wic->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnLoad, &dec)))
        {
            t = DecodeImage(wic, dec);
            dec->Release();
        }
        if (stream) stream->Release();
        wic->Release();
        return t;
    }

    Texture CaptureDisplay(HMONITOR monitor)
    {
        MONITORINFO info{ sizeof(info) };
        if (!GetMonitorInfoW(monitor, &info)) return {};
        const RECT r = info.rcMonitor;
        const int sourceW = r.right - r.left, sourceH = r.bottom - r.top;
        if (sourceW <= 0 || sourceH <= 0) return {};
        const float scale = 1920.0f / (float)(sourceW > sourceH ? sourceW : sourceH);
        const int w = scale < 1.0f ? (int)(sourceW * scale) : sourceW;
        const int h = scale < 1.0f ? (int)(sourceH * scale) : sourceH;
        HDC screen = GetDC(nullptr);
        if (!screen) return {};
        HDC memory = CreateCompatibleDC(screen);
        BITMAPINFO bitmap{};
        bitmap.bmiHeader.biSize = sizeof(bitmap.bmiHeader);
        bitmap.bmiHeader.biWidth = w;
        bitmap.bmiHeader.biHeight = -h;
        bitmap.bmiHeader.biPlanes = 1;
        bitmap.bmiHeader.biBitCount = 32;
        void* bits = nullptr;
        HBITMAP dib = memory ? CreateDIBSection(screen, &bitmap, DIB_RGB_COLORS, &bits, nullptr, 0) : nullptr;
        Texture captured;
        if (dib)
        {
            HGDIOBJ old = SelectObject(memory, dib);
            SetStretchBltMode(memory, HALFTONE);
            SetBrushOrgEx(memory, 0, 0, nullptr);
            if (StretchBlt(memory, 0, 0, w, h, screen, r.left, r.top, sourceW, sourceH, SRCCOPY | CAPTUREBLT))
            {
                GdiFlush();
                auto* pixels = static_cast<uint32_t*>(bits);
                for (size_t i = 0; i < (size_t)w * h; ++i)
                {
                    const uint32_t p = pixels[i];
                    pixels[i] = 0xff000000 | (p & 0xff00) | ((p & 0xff) << 16) | ((p >> 16) & 0xff);
                }
                captured = CreateTexture(pixels, w, h);
            }
            SelectObject(memory, old);
            DeleteObject(dib);
        }
        if (memory) DeleteDC(memory);
        ReleaseDC(nullptr, screen);
        return captured;
    }

    bool SavePixelsPng(const uint8_t* bgra, int w, int h, int stride, const wchar_t* path)
    {
        bool ok = false;
        IWICImagingFactory* wic = nullptr;
        if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))) return false;
        IWICStream* stream = nullptr; IWICBitmapEncoder* enc = nullptr; IWICBitmapFrameEncode* frame = nullptr;
        if (SUCCEEDED(wic->CreateStream(&stream)) && SUCCEEDED(stream->InitializeFromFilename(path, GENERIC_WRITE)) &&
            SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) && SUCCEEDED(enc->Initialize(stream, WICBitmapEncoderNoCache)) &&
            SUCCEEDED(enc->CreateNewFrame(&frame, nullptr)) && SUCCEEDED(frame->Initialize(nullptr)))
        {
            WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
            frame->SetSize((UINT)w, (UINT)h);
            frame->SetPixelFormat(&fmt);
            if (SUCCEEDED(frame->WritePixels((UINT)h, (UINT)stride, (UINT)(stride * h), (BYTE*)bgra)) && SUCCEEDED(frame->Commit()) && SUCCEEDED(enc->Commit()))
                ok = true;
        }
        if (frame) frame->Release();
        if (enc) enc->Release();
        if (stream) stream->Release();
        wic->Release();
        return ok;
    }

    bool SavePng(ID3D11Texture2D* tex, int w, int h, const wchar_t* path)
    {
        D3D11_TEXTURE2D_DESC desc{};
        tex->GetDesc(&desc);
        w = (int)(desc.Width < (UINT)w ? desc.Width : (UINT)w);
        h = (int)(desc.Height < (UINT)h ? desc.Height : (UINT)h);
        desc.Usage = D3D11_USAGE_STAGING; desc.BindFlags = 0; desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ; desc.MiscFlags = 0;
        ID3D11Texture2D* staging = nullptr;
        if (FAILED(device->CreateTexture2D(&desc, nullptr, &staging))) return false;
        context->CopyResource(staging, tex);
        D3D11_MAPPED_SUBRESOURCE map{};
        if (FAILED(context->Map(staging, 0, D3D11_MAP_READ, 0, &map))) { staging->Release(); return false; }
        std::vector<uint8_t> out((size_t)w * h * 4);
        for (int y = 0; y < h; y++)
        {
            const uint8_t* src = (const uint8_t*)map.pData + (size_t)y * map.RowPitch;
            uint8_t* dst = out.data() + (size_t)y * w * 4;
            memcpy(dst, src, (size_t)w * 4);
            for (int x = 0; x < w; x++) dst[x * 4 + 3] = 255;
        }
        context->Unmap(staging, 0);
        staging->Release();
        return SavePixelsPng(out.data(), w, h, w * 4, path);
    }
}

void Texture::Release()
{
    if (srv) { srv->Release(); srv = nullptr; }
    w = h = 0;
}
