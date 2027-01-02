#include "game/ui/language.h"
#include "app/range_background.h"
#include "app/menu/menu_kit.h"
#include "app/range_shader.h"
#include "engine/render/shader.h"
#include "game/maps/alpine_range.h"
#include <d3dcompiler.h>
#include <wincodec.h>
#include <cstring>

namespace {
    using Background = RangeBackground;
    struct Frame {
        float vp[16];
        Vec3 eye;
        float imageScale;  // view aspect / image aspect, or zero for the practice range
        float flash[4];  // left and right targets, padded to a full constant register
    };
    static_assert(sizeof(Frame) == 96);
    // Linear colors before the game's exposure and tone curve.
    constexpr float dark[]{.014f, .019f, .027f, 1}, white[]{1.1f, 1.1f, 1.1f, 1},
        black[]{0, 0, 0, 1}, green[]{0, 1.1f, 0, 1};
}

void RangeBackdrop::menu(MenuKit& kit, Settings& s, HWND window) {
    const std::vector<std::string> names{tr("Original"), tr("Dark"), tr("White"), tr("Black"), tr("Alpine Range (3D)"), tr("Green Screen"), tr("Custom Image")};
    static const std::vector<unsigned> colors{0x86b9e5, 0x171e27, 0xffffff, 0x000000, 0xd89562, 0x00ff00, 0xb3a7db};
    int choice = int(s.rangeBackground);
    if (kit.dropdown(tr("Background"), choice, names, tr("Alpine Range adds cover and stairs. Entering or leaving it resets your position."), colors))
        s.rangeBackground = float(choice);
    if (choice == int(Background::Image)) {
        if (const auto file = picker_.poll(); !file.empty()) {
            const auto utf8 = file.u8string();
            s.rangeImage.assign(utf8.begin(), utf8.end());
            imagePath_.clear();  // choosing the same file also refreshes it
        }
        const bool missing = s.rangeImage.empty();
        const auto start = s.rangeImage.find_last_of("/\\");
        const auto label = missing ? tr("Choose a local image") : s.rangeImage.substr(start == std::string::npos ? 0 : start + 1);
        if (kit.actions(label, "PNG, JPG, BMP", {tr("BROWSE")}) == 0) picker_.open(window, FilePicker::Kind::Image);
        if (!missing && imagePath_ == s.rangeImage && !image_)
            kit.note(tr("This image could not be opened. Choose a local PNG, JPG or BMP up to 8192 pixels per side."));
    }
    if (!error_.empty() && (choice == int(Background::Practice) || choice == int(Background::Image)))
        kit.note(tr("The background could not be drawn. ") + error_);
}

bool RangeBackdrop::readImage(ID3D11Device* device, const std::string& path) {
    const std::filesystem::path file(std::u8string(path.begin(), path.end()));
    if (file.empty() || !file.is_absolute() || !file.has_root_name() || file.root_name().native().size() != 2) return false;
    P<IWICImagingFactory> factory;
    P<IWICBitmapDecoder> decoder;
    P<IWICBitmapFrameDecode> frame;
    P<IWICFormatConverter> rgba;
    GUID format{};
    UINT w = 0, h = 0;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)))
        || FAILED(factory->CreateDecoderFromFilename(file.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder))
        || FAILED(decoder->GetContainerFormat(&format))
        || (format != GUID_ContainerFormatPng && format != GUID_ContainerFormatJpeg && format != GUID_ContainerFormatBmp)
        || FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&w, &h)) || !w || !h || w > 8192 || h > 8192
        || FAILED(factory->CreateFormatConverter(&rgba))
        || FAILED(rgba->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return false;
    std::vector<BYTE> pixels(size_t(w) * h * 4);
    if (FAILED(rgba->CopyPixels(nullptr, w * 4, UINT(pixels.size()), pixels.data()))) return false;
    const CD3D11_TEXTURE2D_DESC desc(DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, w, h, 1, 1, D3D11_BIND_SHADER_RESOURCE, D3D11_USAGE_IMMUTABLE);
    const D3D11_SUBRESOURCE_DATA data{pixels.data(), w * 4, 0};
    P<ID3D11Texture2D> texture;
    if (FAILED(device->CreateTexture2D(&desc, &data, &texture)) || FAILED(device->CreateShaderResourceView(texture.Get(), nullptr, &image_))) return false;
    ratio_ = float(w) / float(h);
    return true;
}

bool RangeBackdrop::prepare(ID3D11Device* d) {
    if (!error_.empty()) return false;
    if (ps_) return true;
    P<ID3DBlob> v, p, log;
    const auto compile = [&](const char* entry, const char* profile, ID3DBlob** out) {
        log.Reset();
        return SUCCEEDED(compileShader(kRangeShader, sizeof(kRangeShader) - 1, entry, profile, D3DCOMPILE_OPTIMIZATION_LEVEL3, out, &log));
    };
    if (!compile("vs", "vs_5_0", &v) || !compile("ps", "ps_5_0", &p)) {
        error_ = log ? static_cast<const char*>(log->GetBufferPointer()) : "Shader compilation failed.";
        return false;
    }
    CD3D11_DEPTH_STENCIL_DESC depth(D3D11_DEFAULT);
    depth.DepthFunc = D3D11_COMPARISON_GREATER_EQUAL;
    CD3D11_RASTERIZER_DESC raster(D3D11_DEFAULT);
    raster.CullMode = D3D11_CULL_NONE;
    CD3D11_SAMPLER_DESC sampler(D3D11_DEFAULT);
    const CD3D11_BUFFER_DESC cb(sizeof(Frame), D3D11_BIND_CONSTANT_BUFFER);
    if (FAILED(d->CreateBuffer(&cb, nullptr, &constants_)) || FAILED(d->CreateRasterizerState(&raster, &raster_))
        || FAILED(sampler_.create(d, sampler)) || FAILED(d->CreateDepthStencilState(&depth, &depth_))
        || FAILED(d->CreateVertexShader(v->GetBufferPointer(), v->GetBufferSize(), nullptr, &vs_))
        || FAILED(d->CreatePixelShader(p->GetBufferPointer(), p->GetBufferSize(), nullptr, &ps_))) {
        error_ = "Direct3D could not create the background resources.";
        return false;
    }
    return true;
}

bool RangeBackdrop::prepareRoom(Renderer& r) {
    if (shadows_) return true;
    auto* d = r.dev();
    auto* ctx = r.ctx();
    P<ID3DBlob> v, p, light, log;
    const auto compile = [&](const char* entry, const char* profile, ID3DBlob** out) {
        log.Reset();
        return SUCCEEDED(compileShader(kRangeShader, sizeof(kRangeShader) - 1, entry, profile, D3DCOMPILE_OPTIMIZATION_LEVEL3, out, &log));
    };
    if (!compile("vsRoom", "vs_5_0", &v) || !compile("psRoom", "ps_5_0", &p) || !compile("vsLight", "vs_5_0", &light)) {
        error_ = log ? static_cast<const char*>(log->GetBufferPointer()) : "Range shader compilation failed.";
        return false;
    }

    static_assert(sizeof(AlpineSolid) == 32);
    const auto& pieces = alpineSolids();
    const UINT count = UINT(pieces.size());
    const CD3D11_BUFFER_DESC buffer(count * UINT(sizeof(AlpineSolid)), D3D11_BIND_SHADER_RESOURCE, D3D11_USAGE_IMMUTABLE,
        0, D3D11_RESOURCE_MISC_BUFFER_STRUCTURED, sizeof(AlpineSolid));
    const D3D11_SUBRESOURCE_DATA data{pieces.data(), 0, 0};
    const CD3D11_SHADER_RESOURCE_VIEW_DESC instances(D3D11_SRV_DIMENSION_BUFFER, DXGI_FORMAT_UNKNOWN, 0, count);
    P<ID3D11Buffer> boxes;
    P<ID3D11VertexShader> vsLight;
    P<ID3D11Texture2D> texture;
    P<ID3D11DepthStencilView> depth;
    constexpr UINT side = 2048;
    const CD3D11_TEXTURE2D_DESC map(DXGI_FORMAT_R32_TYPELESS, side, side, 1, 1, D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE);
    const CD3D11_DEPTH_STENCIL_VIEW_DESC write(D3D11_DSV_DIMENSION_TEXTURE2D, DXGI_FORMAT_D32_FLOAT);
    const CD3D11_SHADER_RESOURCE_VIEW_DESC read(D3D11_SRV_DIMENSION_TEXTURE2D, DXGI_FORMAT_R32_FLOAT, 0, 1);
    CD3D11_SAMPLER_DESC compare(D3D11_DEFAULT);
    compare.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
    compare.ComparisonFunc = D3D11_COMPARISON_GREATER_EQUAL;
    if (FAILED(d->CreateBuffer(&buffer, &data, &boxes)) || FAILED(d->CreateShaderResourceView(boxes.Get(), &instances, &solids_))
        || FAILED(d->CreateVertexShader(v->GetBufferPointer(), v->GetBufferSize(), nullptr, &vsRoom_))
        || FAILED(d->CreateVertexShader(light->GetBufferPointer(), light->GetBufferSize(), nullptr, &vsLight))
        || FAILED(d->CreatePixelShader(p->GetBufferPointer(), p->GetBufferSize(), nullptr, &psRoom_))
        || FAILED(d->CreateTexture2D(&map, nullptr, &texture)) || FAILED(d->CreateDepthStencilView(texture.Get(), &write, &depth))
        || FAILED(d->CreateSamplerState(&compare, &shadowTest_)) || FAILED(d->CreateShaderResourceView(texture.Get(), &read, &shadows_))) {
        error_ = "Direct3D could not create the Alpine Range.";
        return false;
    }
    // The light and the room never move, so render the sun's view just once.
    const CD3D11_VIEWPORT viewport(0.f, 0.f, float(side), float(side));
    ctx->ClearDepthStencilView(depth.Get(), D3D11_CLEAR_DEPTH, 0, 0);
    ctx->OMSetRenderTargets(0, nullptr, depth.Get());
    ctx->RSSetViewports(1, &viewport);
    ctx->IASetInputLayout(nullptr);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->RSSetState(raster_.Get());
    ctx->OMSetDepthStencilState(depth_.Get(), 0);
    ctx->VSSetShader(vsLight.Get(), nullptr, 0);
    ctx->VSSetShaderResources(0, 1, solids_.GetAddressOf());
    ctx->PSSetShader(nullptr, nullptr, 0);
    ctx->DrawInstanced(36, count, 0, 0);
    ctx->OMSetRenderTargets(0, nullptr, nullptr);
    return true;
}

void RangeBackdrop::hit(Vec3 position, double now) {
    if (int side = alpinePlate(position); side >= 0) plateHit_[side] = now;
}

void RangeBackdrop::draw(Renderer& r, const Camera& camera, const Settings& s, double now) {
    const Background mode = Background(int(s.rangeBackground));
    const bool picture = mode == Background::Image;
    if (!picture && mode != Background::Practice) {
        r.targets(mode == Background::Black ? black : mode == Background::White ? white : mode == Background::Green ? green : dark);
        return;
    }
    if (!prepare(r.dev()) || (!picture && !prepareRoom(r))) {
        r.targets(dark);
        return;
    }
    if (!r.targets(dark)) return;
    if (picture && imagePath_ != s.rangeImage) {
        imagePath_ = s.rangeImage;
        image_.Reset();
        try { readImage(r.dev(), imagePath_); }
        catch (const std::exception&) { image_.Reset(); }
    }
    if (picture && !image_) return;
    Frame c{};
    cameraMatrix(camera, r.aspect(), c.vp);
    c.eye = camera.eye;
    for (int i = 0; i < 2; ++i) c.flash[i] = std::clamp(float(1 - (now - plateHit_[i]) * 2.5), 0.f, 1.f);
    c.imageScale = picture ? r.windowWidth() / std::max(1.f, r.windowHeight()) / ratio_ : 0;
    auto* ctx = r.ctx();
    ctx->UpdateSubresource(constants_.Get(), 0, nullptr, &c, 0, 0);
    ctx->IASetInputLayout(nullptr);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->RSSetState(raster_.Get());
    ctx->OMSetDepthStencilState(depth_.Get(), 0);
    ctx->OMSetBlendState(nullptr, nullptr, ~0u);
    ctx->VSSetConstantBuffers(0, 1, constants_.GetAddressOf());
    ctx->PSSetConstantBuffers(0, 1, constants_.GetAddressOf());
    if (!picture) {
        ctx->VSSetShader(vsRoom_.Get(), nullptr, 0);
        ctx->PSSetShader(psRoom_.Get(), nullptr, 0);
        ctx->VSSetShaderResources(0, 1, solids_.GetAddressOf());
        ctx->PSSetShaderResources(1, 1, shadows_.GetAddressOf());
        ctx->PSSetSamplers(1, 1, shadowTest_.GetAddressOf());
        ctx->DrawInstanced(36, UINT(alpineSolids().size()), 0, 0);
        ID3D11ShaderResourceView* none = nullptr;
        ctx->VSSetShaderResources(0, 1, &none);
        ctx->PSSetShaderResources(1, 1, &none);
    }
    ctx->VSSetShader(vs_.Get(), nullptr, 0);
    ctx->PSSetShader(ps_.Get(), nullptr, 0);
    ctx->PSSetSamplers(0, 1, sampler_.GetAddressOf());
    ID3D11ShaderResourceView* srv = picture ? image_.Get() : nullptr;
    ctx->PSSetShaderResources(0, 1, &srv);
    ctx->Draw(3, 0);
    srv = nullptr;
    ctx->PSSetShaderResources(0, 1, &srv);
}
