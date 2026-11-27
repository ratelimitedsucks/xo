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

    Texture LoadImage(const wchar_t* path)
    {
        Texture t;
        IWICImagingFactory* wic = nullptr;
        if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))) return t;
        IWICBitmapDecoder* dec = nullptr; IWICBitmapFrameDecode* frame = nullptr; IWICFormatConverter* conv = nullptr;
        if (SUCCEEDED(wic->CreateDecoderFromFilename(path, nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)) &&
            SUCCEEDED(dec->GetFrame(0, &frame)) && SUCCEEDED(wic->CreateFormatConverter(&conv)) &&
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
        if (dec) dec->Release();
        wic->Release();
        return t;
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
