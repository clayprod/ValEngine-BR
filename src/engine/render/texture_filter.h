// How the textures of the game are read: by whatever draws a material of the game.
#pragma once
#include <d3d11.h>
#include <wrl/client.h>

// Anisotropic even on Low: the menu of VALORANT has this apart from the quality of the textures. Without it, a surface seen at an angle
// reads a small mip, where the neighboring pieces of the texture run into each other: dark grooves turn wide and pale. Checked against a
// picture of the game: each level comes closer to it, up to 16x.
class GameSampler {
public:
    static inline int level = 16;  // what the player chose: 1, 2, 4, 8 or 16

    // desc: how it is at the edges. What does not use the filter of the game is always read in the same way.
    HRESULT create(ID3D11Device* device, D3D11_SAMPLER_DESC desc, bool asGame = true) {
        for (int k = 0; k < kLevels; k++) {
            if (asGame) {
                desc.Filter = k ? D3D11_FILTER_ANISOTROPIC : D3D11_FILTER_MIN_MAG_MIP_LINEAR;
                desc.MaxAnisotropy = 1u << k;
            }
            if (const HRESULT hr = device->CreateSamplerState(&desc, each_[k].ReleaseAndGetAddressOf()); FAILED(hr)) return hr;
        }
        return S_OK;
    }

    ID3D11SamplerState* const* GetAddressOf() const { return each_[now()].GetAddressOf(); }
    ID3D11SamplerState* Get() const { return each_[now()].Get(); }

private:
    static constexpr int kLevels = 5;
    static int now() {
        int k = 0;
        while (k < kLevels - 1 && (2 << k) <= level) k++;
        return k;
    }
    Microsoft::WRL::ComPtr<ID3D11SamplerState> each_[kLevels];
};
