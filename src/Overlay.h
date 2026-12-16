#pragma once

#include "DecorationEngine.h"
#include "Models.h"
#include "Settings.h"
#include "SnowEngine.h"
#include <d2d1_1.h>
#include <d3d11.h>
#include <dcomp.h>
#include <dxgi1_2.h>
#include <wrl/client.h>

class Overlay {
public:
    Overlay() = default;
    ~Overlay();

    bool Create(HINSTANCE instance, const MonitorInfo& monitor);
    void Render(const Scene& scene, const Settings& settings, float deltaSeconds, double nowSeconds, bool reducedMotion);
    void Clear();
    void Reset(const MonitorInfo& monitor);
    HMONITOR Monitor() const;
    std::size_t ParticleCount() const;

private:
    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    bool InitializeGraphics();
    void ReleaseGraphics();
    bool CreateTargetBitmap();
    void EnsureTopmost();

    HWND hwnd_{};
    MonitorInfo monitor_{};
    Microsoft::WRL::ComPtr<ID3D11Device> d3dDevice_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> d3dContext_;
    Microsoft::WRL::ComPtr<IDXGIDevice> dxgiDevice_;
    Microsoft::WRL::ComPtr<ID2D1Factory1> d2dFactory_;
    Microsoft::WRL::ComPtr<ID2D1Device> d2dDevice_;
    Microsoft::WRL::ComPtr<ID2D1DeviceContext> d2dContext_;
    Microsoft::WRL::ComPtr<IDXGISwapChain1> swapChain_;
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> targetBitmap_;
    Microsoft::WRL::ComPtr<IDCompositionDevice> compositionDevice_;
    Microsoft::WRL::ComPtr<IDCompositionTarget> compositionTarget_;
    Microsoft::WRL::ComPtr<IDCompositionVisual> compositionVisual_;
    SnowEngine snow_;
    DecorationEngine decorations_;
    ULONGLONG lastTopmost_{};
};
