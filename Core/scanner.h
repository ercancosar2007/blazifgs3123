#pragma once
#include <Windows.h>
#include <cstdint>
#include <cstring>
#include <vector>
#include <algorithm>
#include <cstdio>
#include "offsets.h"

class PatternScanner {
public:
    // ── Temel pattern arama ───────────────────────────────────────
    static uintptr_t FindPattern(uintptr_t start, size_t size,
                                  const uint8_t* pattern, const char* mask)
    {
        size_t len = strlen(mask);
        for (size_t i = 0; i <= size - len; i++) {
            bool found = true;
            for (size_t j = 0; j < len; j++) {
                if (mask[j] == 'x' && ((uint8_t*)start)[i+j] != pattern[j]) {
                    found = false; break;
                }
            }
            if (found) return start + i;
        }
        return 0;
    }

    // ── RIP-relative çözümleme ────────────────────────────────────
    // match + dispOffset'taki 4 byte'lık signed offset'i al,
    // match + instrSize + offset = gerçek adres
    static uintptr_t ResolveRelative(uintptr_t match, uint32_t dispOffset,
                                      uint32_t instrSize)
    {
        if (!match) return 0;
        int32_t disp = *(int32_t*)(match + dispOffset);
        return match + instrSize + disp;
    }

    // ── Module bilgisi al ──────────────────────────────────────────
    static uintptr_t GetModuleBase(const wchar_t* name) {
        HMODULE mod = GetModuleHandleW(name);
        return mod ? (uintptr_t)mod : 0;
    }

    static size_t GetModuleSize(uintptr_t base) {
        auto* dos = (IMAGE_DOS_HEADER*)base;
        auto* nt  = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
        return nt->OptionalHeader.SizeOfImage;
    }

    static uintptr_t FindGWorld(uintptr_t base, size_t size) {
        // Pattern 1 (en yaygın)
        uint8_t p1[] = { 0x48,0x8B,0x05,0x00,0x00,0x00,0x00,
                          0x48,0x8B,0x88,0x00,0x00,0x00,0x00,
                          0x48,0x85,0xC9,0x74,0x06,0x48,0x8B,0x49,0x70 };
        const char* m1 = "xxx????xxx????xxxxxxxxx";
        uintptr_t r = FindPattern(base, size, p1, m1);
        if (r) return ResolveRelative(r, 3, 7);

        return 0;
    }

    static uintptr_t FindGNames(uintptr_t base, size_t size) {
        // Try Pattern 2 first (more specific and correct)
        uint8_t p2[] = { 0x48,0x89,0x1D,0x00,0x00,0x00,0x00,
                          0x48,0x85,0xDB,0x75 };
        const char* m2 = "xxx????xxxx";
        uintptr_t r = FindPattern(base, size, p2, m2);
        if (r) return ResolveRelative(r, 3, 7);

        // Fallback Pattern 1 (less specific)
        uint8_t p1[] = { 0x48,0x8D,0x0D,0x00,0x00,0x00,0x00,
                          0xE8,0x00,0x00,0x00,0x00 };
        const char* m1 = "xxx????x????";
        r = FindPattern(base, size, p1, m1);
        if (r) return ResolveRelative(r, 3, 7);

        return 0;
    }

    // ── GObjects (FUObjectArray) bul ───────────────────────────────
    // Pattern: 48 8B 05 ?? ?? ?? ?? 48 8B 0C C8 48 8D 04 D1 EB
    static uintptr_t FindGObjects(uintptr_t base, size_t size) {
        uint8_t p1[] = { 0x48,0x8B,0x05,0x00,0x00,0x00,0x00,
                          0x48,0x8B,0x0C,0xC8,0x48,0x8D,0x04,0xD1 };
        const char* m1 = "xxx????xxxxxxxx";
        uintptr_t r = FindPattern(base, size, p1, m1);
        if (r) return ResolveRelative(r, 3, 7);

        uint8_t p2[] = { 0x48,0x8B,0x05,0x00,0x00,0x00,0x00,
                          0x48,0x8B,0x1C,0xC8,0x48,0x85,0xDB };
        const char* m2 = "xxx????xxxxxx";
        r = FindPattern(base, size, p2, m2);
        if (r) return ResolveRelative(r, 3, 7);

        return 0;
    }

    // ── Tümünü otomatik tara ───────────────────────────────────────
    static bool ScanAll() {
        uintptr_t base = (uintptr_t)GetModuleHandleW(NULL);
        size_t size = base ? GetModuleSize(base) : 0;

        if (!base || size == 0) {
            const wchar_t* names[] = {
                L"BlazingSails-Win64-Shipping.exe",
                L"BlazingSails.exe",
                L"BlazingSailsServer-Win64-Shipping.exe"
            };
            for (auto* n : names) {
                base = GetModuleBase(n);
                if (base) { size = GetModuleSize(base); break; }
            }
        }
        if (!base) return false;

        size = (std::min)(size, (size_t)0x10000000);

        auto validateGWorld = [base](uintptr_t gw_addr) -> bool {
            if (!gw_addr) return false;
            __try {
                uintptr_t world = *(uintptr_t*)gw_addr;
                if (world < 0x10000 || world > 0x7FFFFFFFFFFFULL) return false;
                uintptr_t level = *(uintptr_t*)(world + 0x30); // PersistentLevel
                if (level < 0x10000 || level > 0x7FFFFFFFFFFFULL) return false;
                int32_t count = *(int32_t*)(level + 0x98 + 8); // Actors count
                if (count >= 1 && count <= 50000) {
                    return true;
                }
            } __except (EXCEPTION_EXECUTE_HANDLER) {}
            return false;
        };

        uintptr_t gw = 0;
        uintptr_t scanned_gw = FindGWorld(base, size);
        if (scanned_gw && validateGWorld(scanned_gw)) {
            gw = scanned_gw;
            offsets::GWorldScanSuccess = true;
        } else {
            uintptr_t fallback_gw = base + 0x051A4738;
            if (validateGWorld(fallback_gw)) {
                gw = fallback_gw;
            }
            offsets::GWorldScanSuccess = false;
        }

        uintptr_t gn = 0;
        uintptr_t scanned_gn = FindGNames(base, size);
        if (scanned_gn) {
            gn = scanned_gn;
            offsets::GNamesScanSuccess = true;
        } else {
            gn = base + 0x05022C80;
            offsets::GNamesScanSuccess = false;
        }

        uintptr_t go = 0;
        uintptr_t scanned_go = FindGObjects(base, size);
        if (scanned_go) {
            go = scanned_go;
            offsets::GObjectsScanSuccess = true;
        } else {
            go = base + 0x0505F300;
            offsets::GObjectsScanSuccess = false;
        }

        offsets::GWorld   = gw;
        offsets::GNames   = gn;
        offsets::GObjects = go;

        return (gw != 0);
    }

    // ── Dereference helpers ────────────────────────────────────────
    static uintptr_t GetGWorldPtr() {
        return offsets::GWorld ? *(uintptr_t*)offsets::GWorld : 0;
    }
    static uintptr_t GetFNamePool() {
        uintptr_t gnames = offsets::GNames;
        if (!gnames) return 0;

        __try {
            // Case B: gnames is a pointer to FNamePool
            uintptr_t ptrB = *(uintptr_t*)gnames;
            if (ptrB > 0x10000 && ptrB < 0x7FFFFFFFFFFFULL) {
                uintptr_t block0_B = *(uintptr_t*)(ptrB + 0x10);
                if (block0_B > 0x10000 && block0_B < 0x7FFFFFFFFFFFULL) {
                    return ptrB;
                }
            }

            // Case A: gnames is the FNamePool structure itself
            uintptr_t block0_A = *(uintptr_t*)(gnames + 0x10);
            if (block0_A > 0x10000 && block0_A < 0x7FFFFFFFFFFFULL) {
                return gnames;
            }
        } __except(EXCEPTION_EXECUTE_HANDLER) {}

        return gnames;
    }
};
