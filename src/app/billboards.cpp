#include "app/billboards.h"
#include "app/mods.h"
#include "engine/assets/picture.h"
#include "engine/render/model.h"
#include "engine/render/shader.h"
#include <cmath>
#include <cstring>
#include <d3dcompiler.h>

namespace {
    struct Place {
        const char* map;
        Vec3 center;  // on the wall
        float yaw, wide;  // yaw: to where it faces
    };
    constexpr Place kPlaces[]{
#include "app/billboards.inc"
    };
    constexpr const wchar_t* kFiles[]{L"AD_6", L"AD_1", L"AD_2", L"AD_7", L"AD_3", L"AD_4", L"AD_5"};  // the first places of each map are the most seen
    constexpr float kDepth = 14, kFrame = 9;  // cm out of the wall, and around the poster

    constexpr char kShader[] = R"(
cbuffer C : register(b0) { row_major float4x4 vp; float4 q; };
struct V { float4 p : SV_Position; float3 t : T; };
V vs(float3 p : P, float3 t : T) { V o; o.p = mul(vp, float4(p, 1)); o.t = t; return o; }
Texture2D poster : register(t0);
SamplerState sa : register(s0);
float4 ps(V i) : SV_Target {
    float3 c = i.t.x < -.5 ? float3(.035, .04, .05) : poster.Sample(sa, i.t.xy).rgb;
    return float4(c * i.t.z / q.x, 1);
}
)";
    struct Vert { float p[3], t[3]; };
}

bool Billboards::init(ID3D11Device* dev, const std::string& map, std::string& error) {
    std::vector<Vert> vt;
    boards_.clear();
    for (const Place& w : kPlaces) {
        if (map != w.map) continue;
        const Vec3 n{std::cos(w.yaw), std::sin(w.yaw), 0}, right{n.y, -n.x, 0}, up{0, 0, 1};  // right: of who looks at it
        const float x = w.wide / 2, z = w.wide * 9 / 32;
        const UINT from = UINT(vt.size());
        const auto face = [&](const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, bool poster, float light) {
            const Vec3 at[]{a, b, c, d};
            constexpr float kUv[4][2]{{0, 0}, {1, 0}, {1, 1}, {0, 1}};
            for (int k : {0, 1, 2, 0, 2, 3}) vt.push_back({{at[k].x, at[k].y, at[k].z}, {poster ? kUv[k][0] : -1, kUv[k][1], light}});
        };
        const auto point = [&](float side, float high, float out) { return w.center + right * side + up * high + n * out; };
        const float X = x + kFrame, Z = z + kFrame;
        face(point(-X, Z, kDepth), point(X, Z, kDepth), point(X, -Z, kDepth), point(-X, -Z, kDepth), false, 1);
        face(point(-X, Z, 0), point(X, Z, 0), point(X, Z, kDepth), point(-X, Z, kDepth), false, 1.6f);
        face(point(-X, -Z, kDepth), point(X, -Z, kDepth), point(X, -Z, 0), point(-X, -Z, 0), false, .4f);
        face(point(-X, Z, 0), point(-X, Z, kDepth), point(-X, -Z, kDepth), point(-X, -Z, 0), false, .8f);
        face(point(X, Z, kDepth), point(X, Z, 0), point(X, -Z, 0), point(X, -Z, kDepth), false, .8f);
        face(point(-x, z, kDepth + 1), point(x, z, kDepth + 1), point(x, -z, kDepth + 1), point(-x, -z, kDepth + 1), true, .55f);
        boards_.push_back({from, UINT(vt.size()) - from, int(boards_.size()) % kPosters});
    }
    if (boards_.empty()) return true;

    std::vector<TextureCpu> pictures;
    for (const wchar_t* f : kFiles) {
        auto p = pictureIn(embedded(f), 1024);
        if (!p) {
            error = "a poster was not read";
            boards_.clear();
            return false;
        }
        pictures.push_back(std::move(*p));
    }
    posters_ = createTextures(dev, pictures);
    P<ID3DBlob> v, p, e;
    const D3D11_INPUT_ELEMENT_DESC el[] = {{"P", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"T", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0}};
    const CD3D11_BUFFER_DESC bv(UINT(vt.size() * sizeof(Vert)), D3D11_BIND_VERTEX_BUFFER, D3D11_USAGE_IMMUTABLE),
        bc(80, D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
    const D3D11_SUBRESOURCE_DATA dv{vt.data(), 0, 0};
    CD3D11_SAMPLER_DESC sd(D3D11_DEFAULT);
    CD3D11_DEPTH_STENCIL_DESC zd(D3D11_DEFAULT);
    zd.DepthFunc = D3D11_COMPARISON_GREATER;
    CD3D11_RASTERIZER_DESC rd(D3D11_DEFAULT);
    rd.CullMode = D3D11_CULL_NONE;
    const bool ok = SUCCEEDED(compileShader(kShader, sizeof kShader - 1, "vs", "vs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, &v, &e))
        && SUCCEEDED(compileShader(kShader, sizeof kShader - 1, "ps", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, &p, &e))
        && SUCCEEDED(dev->CreateVertexShader(v->GetBufferPointer(), v->GetBufferSize(), nullptr, &vs_))
        && SUCCEEDED(dev->CreatePixelShader(p->GetBufferPointer(), p->GetBufferSize(), nullptr, &ps_))
        && SUCCEEDED(dev->CreateInputLayout(el, 2, v->GetBufferPointer(), v->GetBufferSize(), &il_))
        && SUCCEEDED(dev->CreateBuffer(&bv, &dv, &vb_)) && SUCCEEDED(dev->CreateBuffer(&bc, nullptr, &cb_))
        && SUCCEEDED(sa_.create(dev, sd)) && SUCCEEDED(dev->CreateDepthStencilState(&zd, &ds_)) && SUCCEEDED(dev->CreateRasterizerState(&rd, &rs_));
    if (!ok) {
        error = e ? static_cast<const char*>(e->GetBufferPointer()) : "Direct3D refused the billboards";
        boards_.clear();
    }
    return ok;
}

void Billboards::draw(Renderer& v, const Camera& cam, float exposure) {
    if (boards_.empty()) return;
    ID3D11DeviceContext* x = v.ctx();
    float c[20]{};
    cameraMatrix(cam, v.aspect(), c);
    c[16] = std::max(exposure, .05f);
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(x->Map(cb_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return;
    std::memcpy(m.pData, c, sizeof c);
    x->Unmap(cb_.Get(), 0);
    P<ID3D11RasterizerState> before;
    x->RSGetState(&before);
    const UINT step = sizeof(Vert), zero = 0;
    x->IASetInputLayout(il_.Get());
    x->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    x->IASetVertexBuffers(0, 1, vb_.GetAddressOf(), &step, &zero);
    x->VSSetShader(vs_.Get(), nullptr, 0);
    x->PSSetShader(ps_.Get(), nullptr, 0);
    x->VSSetConstantBuffers(0, 1, cb_.GetAddressOf());
    x->PSSetConstantBuffers(0, 1, cb_.GetAddressOf());
    x->PSSetSamplers(0, 1, sa_.GetAddressOf());
    x->RSSetState(rs_.Get());
    x->OMSetDepthStencilState(ds_.Get(), 0);
    x->OMSetBlendState(nullptr, nullptr, ~0u);
    for (const Board& b : boards_) {
        x->PSSetShaderResources(0, 1, posters_[size_t(b.poster)].GetAddressOf());
        x->Draw(b.count, b.from);
    }
    ID3D11ShaderResourceView* nothing = nullptr;
    x->PSSetShaderResources(0, 1, &nothing);
    x->RSSetState(before.Get());
}
