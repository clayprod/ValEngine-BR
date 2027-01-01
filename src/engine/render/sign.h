#pragma once
#include "engine/render/renderer.h"
#include "engine/render/texture_filter.h"

// A line of text in relief in the air, facing -x, with the first letter in another color. It exists in the world: it has depth,
// perspective and stays behind bots and walls.
class Sign {
public:
    // center: middle of its back
    bool init(ID3D11Device* dev, const std::wstring& text, const Vec3& center, float width, float relief, std::string& error);
    void draw(Renderer& v, const Camera& cam, float exposure, float time);
private:
    template <class T> using P = Microsoft::WRL::ComPtr<T>;
    P<ID3D11VertexShader> vs_;
    P<ID3D11PixelShader> ps_;
    P<ID3D11InputLayout> il_;
    P<ID3D11Buffer> vb_, cb_;
    P<ID3D11ShaderResourceView> tex_;
    GameSampler sa_;
    P<ID3D11BlendState> bl_;
    P<ID3D11DepthStencilState> ds_;
    UINT vertices_ = 0;
    float boundary_ = 0;
    bool ok_ = false;
};
