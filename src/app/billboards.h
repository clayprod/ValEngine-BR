// The billboards on the walls of the maps. They are only seen: nobody runs into them and no bullet stops there, and they are above the
// head of everybody, so they hide no one.
#pragma once
#include "engine/render/renderer.h"
#include "engine/render/texture_filter.h"

class Billboards {
public:
    bool init(ID3D11Device* dev, const std::string& map, std::string& error);  // true with none, in a place that has no walls for them
    void draw(Renderer& v, const Camera& cam, float exposure);
private:
    template <class T> using P = Microsoft::WRL::ComPtr<T>;
    static constexpr int kPosters = 7;
    struct Board { UINT from = 0, count = 0; int poster = 0; };
    std::vector<Board> boards_;
    std::vector<P<ID3D11ShaderResourceView>> posters_;
    P<ID3D11VertexShader> vs_;
    P<ID3D11PixelShader> ps_;
    P<ID3D11InputLayout> il_;
    P<ID3D11Buffer> vb_, cb_;
    P<ID3D11DepthStencilState> ds_;
    P<ID3D11RasterizerState> rs_;
    GameSampler sa_;
};
