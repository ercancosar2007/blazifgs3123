#pragma once
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dwmapi.lib")

#include <Windows.h>
#include <dwmapi.h>
#include <d3d11.h>
#include <dxgi.h>

#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

class Overlay {
    HWND hwnd = nullptr;
    WNDCLASSEXW wc = {};
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    IDXGISwapChain* sc = nullptr;
    ID3D11RenderTargetView* rtv = nullptr;
    bool alive = true;

public:
    int Width = 1920, Height = 1080;

    static HWND FindGameWindow() {
        HWND h = nullptr;
        EnumWindows([](HWND hwnd, LPARAM lp) -> BOOL {
            wchar_t cls[256];
            GetClassNameW(hwnd, cls, 256);
            if (wcsstr(cls, L"UnrealWindow")) {
                *(HWND*)lp = hwnd; return FALSE;
            }
            return TRUE;
        }, (LPARAM)&h);
        return h;
    }

    bool Init() {
        wchar_t clsName[64];
        swprintf(clsName, 64, L"GhostProtocol_%04X", (uint32_t)(uintptr_t)&clsName);

        wc = { sizeof(WNDCLASSEXW), CS_CLASSDC,
               [](HWND h, UINT m, WPARAM w, LPARAM l) -> LRESULT {
                   if (ImGui_ImplWin32_WndProcHandler(h, m, w, l)) return true;
                   if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
                   return DefWindowProc(h, m, w, l);
               }, 0, 0, GetModuleHandleW(nullptr),
               nullptr, LoadCursor(nullptr, IDC_ARROW), nullptr, nullptr,
               clsName, nullptr };
        RegisterClassExW(&wc);

        Width  = GetSystemMetrics(SM_CXSCREEN);
        Height = GetSystemMetrics(SM_CYSCREEN);

        hwnd = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            clsName, L"GP", WS_POPUP, 0, 0, Width, Height,
            nullptr, nullptr, wc.hInstance, nullptr);
        if (!hwnd) return false;

        SetLayeredWindowAttributes(hwnd, RGB(0,0,0), 255, LWA_ALPHA);
        MARGINS m = {-1}; DwmExtendFrameIntoClientArea(hwnd, &m);

        DXGI_SWAP_CHAIN_DESC sd{};
        sd.BufferCount = 2;
        sd.BufferDesc.Width = Width;
        sd.BufferDesc.Height = Height;
        sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.BufferDesc.RefreshRate = {0, 1};
        sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.OutputWindow = hwnd;
        sd.SampleDesc = {1, 0};
        sd.Windowed = TRUE;
        sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
        sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;

        D3D_FEATURE_LEVEL fl;
        if (FAILED(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
                nullptr, 0, D3D11_SDK_VERSION, &sd, &sc, &device, &fl, &ctx)))
            return false;

        ID3D11Texture2D* back = nullptr;
        sc->GetBuffer(0, IID_PPV_ARGS(&back));
        device->CreateRenderTargetView(back, nullptr, &rtv);
        back->Release();

        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
        io.Fonts->AddFontDefault();

        ImGui_ImplWin32_Init(hwnd);
        ImGui_ImplDX11_Init(device, ctx);

        ShowWindow(hwnd, SW_SHOW);
        UpdateWindow(hwnd);

        ApplyTheme();
        return true;
    }

    void BeginFrame() {
        // Game window'unu takip et
        HWND gameWnd = FindGameWindow();
        if (gameWnd) {
            RECT rc{};
            GetClientRect(gameWnd, &rc);
            POINT tl{0,0};
            ClientToScreen(gameWnd, &tl);
            int w = rc.right - rc.left;
            int h = rc.bottom - rc.top;
            if (w > 100 && h > 100) {
                RECT currentOverlayRect{};
                GetWindowRect(hwnd, &currentOverlayRect);
                
                if (w != Width || h != Height || tl.x != currentOverlayRect.left || tl.y != currentOverlayRect.top) {
                    Width = w;
                    Height = h;
                    SetWindowPos(hwnd, HWND_TOPMOST, tl.x, tl.y, w, h,
                                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
                    // Resize DXGI swapchain + RTV
                    if (rtv) { rtv->Release(); rtv = nullptr; }
                    ctx->OMSetRenderTargets(0, nullptr, nullptr);
                    sc->ResizeBuffers(0, Width, Height, DXGI_FORMAT_UNKNOWN, 0);
                    ID3D11Texture2D* back = nullptr;
                    sc->GetBuffer(0, IID_PPV_ARGS(&back));
                    device->CreateRenderTargetView(back, nullptr, &rtv);
                    back->Release();
                }
            }
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
    }

    void EndFrame() {
        ImGui::Render();
        const float clear[4] = {0,0,0,0};
        ctx->OMSetRenderTargets(1, &rtv, nullptr);
        ctx->ClearRenderTargetView(rtv, clear);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        sc->Present(0, 0);
    }

    void SetClickable(bool on) {
        LONG ex = GetWindowLongW(hwnd, GWL_EXSTYLE);
        ex = on ? (ex & ~WS_EX_TRANSPARENT) : (ex | WS_EX_TRANSPARENT);
        SetWindowLongW(hwnd, GWL_EXSTYLE, ex);
    }

    bool IsAlive() const { return alive; }

    void Shutdown() {
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        if (rtv) { rtv->Release(); rtv = nullptr; }
        if (sc)  { sc->Release(); sc = nullptr; }
        if (ctx) { ctx->Release(); ctx = nullptr; }
        if (device) { device->Release(); device = nullptr; }
        if (hwnd) { DestroyWindow(hwnd); hwnd = nullptr; }
        UnregisterClassW(wc.lpszClassName, wc.hInstance);
    }

    bool ProcessMessages() {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) { alive = false; return false; }
        }
        return true;
    }

    void ApplyTheme() {
        ImGuiStyle& s = ImGui::GetStyle();
        s.WindowRounding = 8.f; s.FrameRounding = 4.f; s.GrabRounding = 4.f;
        s.ChildRounding = 6.f; s.PopupRounding = 6.f;
        s.WindowBorderSize = 1.f; s.FrameBorderSize = 0.f;
        s.WindowPadding = {12, 12}; s.FramePadding = {8, 5};
        s.ItemSpacing = {10, 8}; s.ScrollbarSize = 10.f;
        s.ScrollbarRounding = 8.f; s.GrabMinSize = 8.f;
        s.WindowTitleAlign = {0.5f, 0.5f};

        ImVec4* c = s.Colors;
        c[ImGuiCol_WindowBg]         = {0.06f,0.06f,0.08f,0.97f};
        c[ImGuiCol_ChildBg]          = {0.08f,0.08f,0.10f,1.00f};
        c[ImGuiCol_Border]           = {0.20f,0.20f,0.24f,0.50f};
        c[ImGuiCol_FrameBg]          = {0.12f,0.12f,0.14f,1.00f};
        c[ImGuiCol_FrameBgHovered]   = {0.18f,0.18f,0.20f,1.00f};
        c[ImGuiCol_FrameBgActive]    = {0.24f,0.24f,0.26f,1.00f};
        c[ImGuiCol_TitleBg]          = {0.06f,0.06f,0.08f,1.00f};
        c[ImGuiCol_TitleBgActive]    = {0.08f,0.08f,0.10f,1.00f};
        c[ImGuiCol_CheckMark]        = {1.00f,1.00f,1.00f,1.00f};
        c[ImGuiCol_SliderGrab]       = {0.70f,0.70f,0.70f,1.00f};
        c[ImGuiCol_SliderGrabActive] = {1.00f,1.00f,1.00f,1.00f};
        c[ImGuiCol_Button]           = {0.14f,0.14f,0.16f,1.00f};
        c[ImGuiCol_ButtonHovered]    = {0.22f,0.22f,0.25f,1.00f};
        c[ImGuiCol_ButtonActive]     = {0.30f,0.30f,0.34f,1.00f};
        c[ImGuiCol_Header]           = {0.14f,0.14f,0.16f,1.00f};
        c[ImGuiCol_HeaderHovered]    = {0.22f,0.22f,0.25f,1.00f};
        c[ImGuiCol_HeaderActive]     = {0.30f,0.30f,0.34f,1.00f};
        c[ImGuiCol_Tab]              = {0.10f,0.10f,0.12f,1.00f};
        c[ImGuiCol_TabHovered]       = {0.22f,0.22f,0.25f,1.00f};
        c[ImGuiCol_TabActive]        = {0.18f,0.18f,0.20f,1.00f};
        c[ImGuiCol_Text]             = {0.92f,0.92f,0.94f,1.00f};
        c[ImGuiCol_TextDisabled]     = {0.42f,0.42f,0.46f,1.00f};
        c[ImGuiCol_Separator]        = {0.20f,0.20f,0.24f,0.50f};
        c[ImGuiCol_ScrollbarBg]      = {0.06f,0.06f,0.08f,0.50f};
        c[ImGuiCol_ScrollbarGrab]    = {0.20f,0.20f,0.24f,1.00f};
        c[ImGuiCol_ScrollbarGrabHovered] = {0.28f,0.28f,0.32f,1.00f};
        c[ImGuiCol_ScrollbarGrabActive]  = {0.36f,0.36f,0.40f,1.00f};
    }
};
