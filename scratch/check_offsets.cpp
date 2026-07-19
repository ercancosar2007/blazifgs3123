#include <windows.h>
#include <iostream>
#include <vector>
#include <string>
#include <algorithm>

// Replicate scanner.h logic
uintptr_t FindPattern(uintptr_t start, size_t size, const uint8_t* pattern, const char* mask) {
    size_t len = strlen(mask);
    for (size_t i = 0; i <= size - len; i++) {
        bool found = true;
        for (size_t j = 0; j < len; j++) {
            if (mask[j] == 'x' && ((uint8_t*)start)[i+j] != pattern[j]) {
                found = false;
                break;
            }
        }
        if (found) return start + i;
    }
    return 0;
}

uintptr_t ResolveRelative(uintptr_t match, uint32_t dispOffset, uint32_t instrSize) {
    if (!match) return 0;
    int32_t disp = *(int32_t*)(match + dispOffset);
    return match + instrSize + disp;
}

int main() {
    const wchar_t* exePath = L"C:\\Program Files (x86)\\Steam\\steamapps\\common\\Blazing Sails\\BlazingSails\\Binaries\\Win64\\BlazingSails-Win64-Shipping.exe";
    std::wcout << L"[+] Loading executable: " << exePath << std::endl;
    
    HMODULE hMod = LoadLibraryExW(exePath, NULL, DONT_RESOLVE_DLL_REFERENCES | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    if (!hMod) {
        std::cerr << "[-] Failed to load executable. Error: " << GetLastError() << std::endl;
        return 1;
    }
    
    // Clear lowest 2 bits of handle if LOAD_LIBRARY_AS_IMAGE_RESOURCE is used
    uintptr_t base = (uintptr_t)hMod & ~0x3;
    std::cout << "[+] Loaded at virtual base: 0x" << std::hex << base << std::endl;
    
    // Parse NT headers for image size
    auto* dos = (IMAGE_DOS_HEADER*)base;
    auto* nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
    size_t size = nt->OptionalHeader.SizeOfImage;
    std::cout << "[+] Size of image: 0x" << std::hex << size << " bytes" << std::endl;
    
    // Limit size to .text section or first 256MB
    size = (std::min)(size, (size_t)0x10000000);
    
    // ── GWorld Scan ──
    uint8_t p1[] = { 0x48,0x8B,0x05,0x00,0x00,0x00,0x00,
                      0x48,0x8B,0x88,0x00,0x00,0x00,0x00,
                      0x48,0x85,0xC9,0x74,0x06,0x48,0x8B,0x49,0x70 };
    const char* m1 = "xxx????xxx????xxxxxxx";
    uintptr_t r1 = FindPattern(base, size, p1, m1);
    uintptr_t gw1 = r1 ? ResolveRelative(r1, 3, 7) : 0;
    
    uint8_t p2[] = { 0x48,0x8B,0x05,0x00,0x00,0x00,0x00,
                      0x48,0x85,0xC0,0x74 };
    const char* m2 = "xxx????xxxx";
    uintptr_t r2 = FindPattern(base, size, p2, m2);
    uintptr_t gw2 = r2 ? ResolveRelative(r2, 3, 7) : 0;
    
    // ── GNames Scan ──
    uint8_t gp1[] = { 0x48,0x8D,0x0D,0x00,0x00,0x00,0x00,
                      0xE8,0x00,0x00,0x00,0x00 };
    const char* gm1 = "xxx????x????";
    uintptr_t gr1 = FindPattern(base, size, gp1, gm1);
    uintptr_t gn1 = gr1 ? ResolveRelative(gr1, 3, 7) : 0;
    
    uint8_t gp2[] = { 0x48,0x89,0x1D,0x00,0x00,0x00,0x00,
                      0x48,0x85,0xDB,0x75 };
    const char* gm2 = "xxx????xxxx";
    uintptr_t gr2 = FindPattern(base, size, gp2, gm2);
    uintptr_t gn2 = gr2 ? ResolveRelative(gr2, 3, 7) : 0;
    
    // ── GObjects Scan ──
    uint8_t go1[] = { 0x48,0x8B,0x05,0x00,0x00,0x00,0x00,
                      0x48,0x8B,0x0C,0xC8,0x48,0x8D,0x04,0xD1 };
    const char* gom1 = "xxx????xxxxxxxx";
    uintptr_t gor1 = FindPattern(base, size, go1, gom1);
    uintptr_t go_addr1 = gor1 ? ResolveRelative(gor1, 3, 7) : 0;
    
    uint8_t go2[] = { 0x48,0x8B,0x05,0x00,0x00,0x00,0x00,
                      0x48,0x8B,0x1C,0xC8,0x48,0x85,0xDB };
    const char* gom2 = "xxx????xxxxxx";
    uintptr_t gor2 = FindPattern(base, size, go2, gom2);
    uintptr_t go_addr2 = gor2 ? ResolveRelative(gor2, 3, 7) : 0;
    
    std::cout << "\n=== Scan Results ===" << std::endl;
    if (gw1) std::cout << "GWorld (Pattern 1): Offset 0x" << std::hex << (gw1 - base) << " (Address 0x" << gw1 << ")" << std::endl;
    if (gw2) std::cout << "GWorld (Pattern 2): Offset 0x" << std::hex << (gw2 - base) << " (Address 0x" << gw2 << ")" << std::endl;
    if (!gw1 && !gw2) std::cout << "GWorld: NOT FOUND" << std::endl;
    
    if (gn1) std::cout << "GNames (Pattern 1): Offset 0x" << std::hex << (gn1 - base) << " (Address 0x" << gn1 << ")" << std::endl;
    if (gn2) std::cout << "GNames (Pattern 2): Offset 0x" << std::hex << (gn2 - base) << " (Address 0x" << gn2 << ")" << std::endl;
    if (!gn1 && !gn2) std::cout << "GNames: NOT FOUND" << std::endl;
    
    if (go_addr1) std::cout << "GObjects (Pattern 1): Offset 0x" << std::hex << (go_addr1 - base) << " (Address 0x" << go_addr1 << ")" << std::endl;
    if (go_addr2) std::cout << "GObjects (Pattern 2): Offset 0x" << std::hex << (go_addr2 - base) << " (Address 0x" << go_addr2 << ")" << std::endl;
    if (!go_addr1 && !go_addr2) std::cout << "GObjects: NOT FOUND" << std::endl;
    
    std::cout << "\n=== Fallback Comparison ===" << std::endl;
    std::cout << "GWorld Fallback:  0x51A4738" << std::endl;
    std::cout << "GNames Fallback:  0x5022C80" << std::endl;
    std::cout << "GObjects Fallback: 0x505F300" << std::endl;
    
    FreeLibrary(hMod);
    return 0;
}
