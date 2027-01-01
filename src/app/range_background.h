// Flat backgrounds and the 3D Alpine Range, whose solids also drive collision.
#pragma once
#include "app/file_picker.h"
#include "engine/render/renderer.h"
#include "engine/render/texture_filter.h"
#include "game/settings/settings.h"

class MenuKit;

class RangeBackdrop {
public:
    void menu(MenuKit& kit, Settings& settings, HWND window);
    void hit(Vec3 position, double now);
    void draw(Renderer& renderer, const Camera& camera, const Settings& settings, double now);
private:
    template <class T> using P = Microsoft::WRL::ComPtr<T>;
    bool prepare(ID3D11Device* device);
    bool prepareRoom(Renderer& renderer);
    bool readImage(ID3D11Device* device, const std::string& path);
    FilePicker picker_;
    std::string imagePath_, error_;
    float ratio_ = 1;
    double plateHit_[2]{-1,-1};
    P<ID3D11ShaderResourceView> image_;
    P<ID3D11Buffer> constants_;
    P<ID3D11DepthStencilState> depth_;
    GameSampler sampler_;
    P<ID3D11RasterizerState> raster_;
    P<ID3D11VertexShader> vs_;
    P<ID3D11PixelShader> ps_;
    P<ID3D11ShaderResourceView> solids_, shadows_;
    P<ID3D11SamplerState> shadowTest_;
    P<ID3D11VertexShader> vsRoom_;
    P<ID3D11PixelShader> psRoom_;
};
