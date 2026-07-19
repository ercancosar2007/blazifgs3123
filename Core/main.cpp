#include <Windows.h>
#include <cstdio>
#include <thread>
#include <atomic>
#include <chrono>

#include "sdk.h"
#include "offsets.h"
#include "scanner.h"
#include "game.h"
#include "esp.h"
#include "aimbot.h"
#include "features.h"
#include "menu.h"
#include "overlay.h"
#include "config.h"
#include "bypass.h"  // ProcessAnalysis
#include "hwid_spoofer.h"  // HardwareResearch

#ifndef _DEBUG
#define printf(...) ((void)0)
#endif

// ── Global pointers (initialized in MainThread) ─────────────────────────
static GameReader*      g_Game      = nullptr;
static EspRenderer*     g_ESP       = nullptr;
static Aimbot*          g_Aimbot    = nullptr;
static FeatureManager*  g_Features  = nullptr;
static Menu*            g_Menu      = nullptr;
static Overlay*         g_Overlay   = nullptr;
static Config*          g_Config    = nullptr;

static std::atomic<bool> g_Running(true);

// ── Get DLL directory for config/log ─────────────────────────────────────
void GetDllDir(char* buf, size_t size, HMODULE hModule) {
    GetModuleFileNameA(hModule, buf, (DWORD)size);
    char* slash = strrchr(buf, '\\');
    if (slash) *slash = '\0';
}

// ── Ana thread ──────────────────────────────────────────────────────────
DWORD WINAPI MainThread(LPVOID lpParam) {
    HMODULE hSelf = (HMODULE)lpParam;

    // DLL dizinini al
    char dllDir[MAX_PATH];
    GetDllDir(dllDir, sizeof(dllDir), hSelf);

    // Config path
    char cfgPath[MAX_PATH];
    sprintf_s(cfgPath, "%s\\ghost_config.ini", dllDir);

    printf("==================================================\n");
    printf("  GHOST PROTOCOL v3.0 - BLAZING SAILS\n");
    printf("==================================================\n\n");

    // ── Config ────────────────────────────────────────────────────────
    g_Config = new Config(cfgPath);
    g_Config->Load();

    // ── Pattern scanner ───────────────────────────────────────────────
    printf("[GP] Scanning for engine globals...\n");
    if (!PatternScanner::ScanAll()) {
        printf("[GP] FATAL: Pattern scan failed. Check offsets or game version.\n");
        MessageBoxA(NULL, "Pattern scan failed!\nGWorld/GNames not found.\nIs Blazing Sails running?",
                    "Ghost Protocol - Error", MB_OK | MB_ICONERROR);
        delete g_Config;
        FreeLibraryAndExitThread(hSelf, 1);
        return 1;
    }

    // ── Game reader ───────────────────────────────────────────────────
    g_Game = new GameReader();
    if (!g_Game->Init()) {
        printf("[GP] FATAL: GameReader init failed.\n");
        MessageBoxA(NULL, "Game reader init failed!", "Error", MB_OK);
        delete g_Game; delete g_Config;
        FreeLibraryAndExitThread(hSelf, 1);
        return 1;
    }

    // ── Process analysis + hardware research ──────────────────────────────────────────
    DWORD gamePID = GetCurrentProcessId();
    ProcessAnalysis::InitAll(gamePID);
    HardwareResearch::InitAll();

    // ── Overlay ──────────────────────────────────────────────────────
    g_Overlay = new Overlay();
    if (!g_Overlay->Init()) {
        printf("[GP] FATAL: Overlay creation failed.\n");
        MessageBoxA(NULL, "Overlay failed!\n", "Error", MB_OK);
        delete g_Game; delete g_Config;
        FreeLibraryAndExitThread(hSelf, 1);
        return 1;
    }

    // ── ESP + Aimbot + Features ──────────────────────────────────────
    g_ESP      = new EspRenderer(*g_Game);
    g_Aimbot   = new Aimbot(*g_Game);
    g_ESP->aimbot = g_Aimbot;
    g_Features = new FeatureManager(*g_Game);

    // ── Menu ─────────────────────────────────────────────────────────
    g_Menu = new Menu(*g_Overlay, *g_ESP, *g_Aimbot, *g_Features, *g_Game, *g_Config);
    g_Menu->LoadAllConfig();

    printf("[GP] All systems initialized.\n");
    printf("[GP] INSERT = Menu  |  HOME = Exit\n");

    // ── Main loop ────────────────────────────────────────────────────
    auto lastTime = std::chrono::high_resolution_clock::now();
    int frameCount = 0;

    while (g_Running.load() && g_Overlay->IsAlive()) {
        // HOME = exit
        if (GetAsyncKeyState(VK_HOME) & 0x8000)
            break;

        // Window messages
        if (!g_Overlay->ProcessMessages())
            break;

        // Game update (every frame)
        g_Game->Update();

        // Features apply (every frame)
        g_Features->ApplyAll();

        // Aimbot (every frame)
        g_Aimbot->Run(g_Overlay->Width, g_Overlay->Height);

        // Render
        g_Overlay->BeginFrame();

        // ESP draw
        g_ESP->Render(g_Overlay->Width, g_Overlay->Height);

        // Menu draw (INSERT handled inside)
        g_Menu->Render();

        g_Overlay->EndFrame();

        // FPS limiter (~60 FPS)
        frameCount++;
        auto now = std::chrono::high_resolution_clock::now();
        auto elapsed = std::chrono::duration<float, std::milli>(now - lastTime).count();
        float targetMs = 16.67f; // 60 FPS
        if (elapsed < targetMs) {
            std::this_thread::sleep_for(
                std::chrono::duration<float, std::milli>(targetMs - elapsed));
        }
        lastTime = std::chrono::high_resolution_clock::now();
    }

    // ── Cleanup ──────────────────────────────────────────────────────
    printf("[GP] Shutting down...\n");

    g_Menu->SaveAllConfig();
    g_Features->RestoreAll();

    delete g_Menu;
    delete g_Features;
    delete g_Aimbot;
    delete g_ESP;
    delete g_Overlay;
    delete g_Game;
    delete g_Config;

    printf("[GP] Clean shutdown.\n");
    FreeLibraryAndExitThread(hSelf, 0);
    return 0;
}

// ── DllMain ────────────────────────────────────────────────────────────
BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID lpReserved) {
    switch (reason) {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hModule);
        CreateThread(nullptr, 0, MainThread, hModule, 0, nullptr);
        break;
    case DLL_PROCESS_DETACH:
        g_Running.store(false);
        Sleep(150); // Temiz çıkış için thread'in kapanmasını bekle
        break;
    }
    return TRUE;
}
