#include "Overlay.h"

#include <d2d1helper.h>
#include <algorithm>

namespace {
constexpr wchar_t OverlayClassName[] = L"WinterWindowsOverlayClass";
}

Overlay::~Overlay() {
    ReleaseGraphics();
    if (hwnd_) {
        DestroyWindow(hwnd_);
    }
}

bool Overlay::Create(HINSTANCE instance, const MonitorInfo& monitor) {
    monitor_ = monitor;
    WNDCLASSEXW windowClass{sizeof(windowClass)};
    windowClass.lpfnWndProc = WindowProc;
    windowClass.hInstance = instance;
    windowClass.lpszClassName = OverlayClassName;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassExW(&windowClass) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }
    hwnd_ = CreateWindowExW(
        WS_EX_NOREDIRECTIONBITMAP | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
        OverlayClassName, L"WinterWindows", WS_POPUP,
        monitor.bounds.left, monitor.bounds.top, monitor.bounds.right - monitor.bounds.left, monitor.bounds.bottom - monitor.bounds.top,
        nullptr, nullptr, instance, this);
    if (!hwnd_ || !InitializeGraphics()) {
        return false;
    }
    snow_.Reset(monitor_);
    ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
    EnsureTopmost();
    return true;
}

bool Overlay::InitializeGraphics() {
    ReleaseGraphics();
    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    HRESULT result = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels, static_cast<UINT>(std::size(levels)), D3D11_SDK_VERSION, &d3dDevice_, nullptr, &d3dContext_);
    if (FAILED(result)) {
        result = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, levels, static_cast<UINT>(std::size(levels)), D3D11_SDK_VERSION, &d3dDevice_, nullptr, &d3dContext_);
    }
    if (FAILED(result) || FAILED(d3dDevice_.As(&dxgiDevice_))) {
        return false;
    }

    D2D1_FACTORY_OPTIONS options{};
    result = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), &options, reinterpret_cast<void**>(d2dFactory_.GetAddressOf()));
    if (FAILED(result) || FAILED(D2D1CreateDevice(dxgiDevice_.Get(), nullptr, &d2dDevice_)) || FAILED(d2dDevice_->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &d2dContext_))) {
        return false;
    }
    d2dContext_->SetDpi(96.0f, 96.0f);
    d2dContext_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    DXGI_SWAP_CHAIN_DESC1 description{};
    description.Width = std::max<LONG>(1, monitor_.bounds.right - monitor_.bounds.left);
    description.Height = std::max<LONG>(1, monitor_.bounds.bottom - monitor_.bounds.top);
    description.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    description.SampleDesc.Count = 1;
    description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    description.BufferCount = 2;
    description.Scaling = DXGI_SCALING_STRETCH;
    description.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    description.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;

    Microsoft::WRL::ComPtr<IDXGIFactory2> factory;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))) || FAILED(factory->CreateSwapChainForComposition(dxgiDevice_.Get(), &description, nullptr, &swapChain_))) {
        return false;
    }
    if (FAILED(DCompositionCreateDevice(dxgiDevice_.Get(), IID_PPV_ARGS(&compositionDevice_))) ||
        FAILED(compositionDevice_->CreateTargetForHwnd(hwnd_, true, &compositionTarget_)) ||
        FAILED(compositionDevice_->CreateVisual(&compositionVisual_)) ||
        FAILED(compositionVisual_->SetContent(swapChain_.Get())) ||
        FAILED(compositionTarget_->SetRoot(compositionVisual_.Get())) ||
        FAILED(compositionDevice_->Commit())) {
        return false;
    }
    return CreateTargetBitmap();
}

bool Overlay::CreateTargetBitmap() {
    Microsoft::WRL::ComPtr<IDXGISurface> surface;
    if (FAILED(swapChain_->GetBuffer(0, IID_PPV_ARGS(&surface)))) {
        return false;
    }
    const auto properties = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.0f, 96.0f);
    if (FAILED(d2dContext_->CreateBitmapFromDxgiSurface(surface.Get(), &properties, &targetBitmap_))) {
        return false;
    }
    d2dContext_->SetTarget(targetBitmap_.Get());
    return true;
}

void Overlay::ReleaseGraphics() {
    if (d2dContext_) {
        d2dContext_->SetTarget(nullptr);
    }
    targetBitmap_.Reset();
    compositionVisual_.Reset();
    compositionTarget_.Reset();
    compositionDevice_.Reset();
    swapChain_.Reset();
    d2dContext_.Reset();
    d2dDevice_.Reset();
    d2dFactory_.Reset();
    dxgiDevice_.Reset();
    d3dContext_.Reset();
    d3dDevice_.Reset();
}

void Overlay::Render(const Scene& scene, const Settings& settings, float deltaSeconds, double nowSeconds, bool reducedMotion) {
    if (!d2dContext_ || !swapChain_) {
        return;
    }
    snow_.Update(deltaSeconds, nowSeconds, scene, settings, reducedMotion);
    d2dContext_->BeginDraw();
    d2dContext_->SetTransform(D2D1::Matrix3x2F::Identity());
    d2dContext_->Clear(D2D1::ColorF(0, 0.0f));
    snow_.Draw(d2dContext_.Get(), scene, settings, nowSeconds);
    decorations_.Draw(d2dContext_.Get(), scene, settings, nowSeconds);
    d2dContext_->SetTransform(D2D1::Matrix3x2F::Identity());
    const HRESULT drawResult = d2dContext_->EndDraw();
    const HRESULT presentResult = drawResult == D2DERR_RECREATE_TARGET ? E_FAIL : swapChain_->Present(0, 0);
    if (FAILED(drawResult) || FAILED(presentResult)) {
        InitializeGraphics();
    }
    EnsureTopmost();
}

void Overlay::Clear() {
    if (!d2dContext_ || !swapChain_) {
        return;
    }
    d2dContext_->BeginDraw();
    d2dContext_->Clear(D2D1::ColorF(0, 0.0f));
    if (SUCCEEDED(d2dContext_->EndDraw())) {
        swapChain_->Present(0, 0);
    }
}

void Overlay::Reset(const MonitorInfo& monitor) {
    monitor_ = monitor;
    if (hwnd_) {
        SetWindowPos(hwnd_, HWND_TOPMOST, monitor.bounds.left, monitor.bounds.top, monitor.bounds.right - monitor.bounds.left, monitor.bounds.bottom - monitor.bounds.top, SWP_NOACTIVATE);
    }
    snow_.Reset(monitor);
    InitializeGraphics();
}

HMONITOR Overlay::Monitor() const {
    return monitor_.handle;
}

std::size_t Overlay::ParticleCount() const {
    return snow_.ParticleCount();
}

void Overlay::EnsureTopmost() {
    const ULONGLONG now = GetTickCount64();
    if (now - lastTopmost_ > 1500) {
        SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        lastTopmost_ = now;
    }
}

LRESULT CALLBACK Overlay::WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    Overlay* overlay = reinterpret_cast<Overlay*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
        overlay = static_cast<Overlay*>(create->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(overlay));
    }
    switch (message) {
        case WM_NCHITTEST:
            return HTTRANSPARENT;
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_NCDESTROY:
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            break;
        default:
            break;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}
