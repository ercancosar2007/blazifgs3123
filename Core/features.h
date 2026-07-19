#pragma once
#include "game.h"
#include "sdk.h"
#include "offsets.h"
#include "scanner.h"
#include <vector>

// Tüm read/write direkt bellek erişimi (internal DLL = direkt pointer)
struct FeaturesConfig {
    bool godMode       = false;
    bool unlimitedRes  = false;   // sınırsız altın + mermi
    bool speedHack     = false;
    bool noRecoil      = false;
    bool noSpread      = false;
    bool flyHack       = false;
    bool rapidFire     = false;
    float speedMult    = 3.f;
    float flySpeed     = 500.f;

    // Position Manipulation Research
    bool teleportSave  = false;   // F9 ile kaydet
    bool teleportLoad  = false;   // F10 ile yükle
};

inline bool SafeCheckHealth(uintptr_t local, uintptr_t health_offset) {
    if (local < 0x10000) return false;
    int32_t hp = SafeReadLocal<int32_t>(local + health_offset, 0);
    return (hp > 0 && hp <= 100000);
}

class FeatureManager {
    GameReader& game;
    FVector savedPos;
    bool hasSavedPos = false;

    // NOP patch kayıtları
    struct Patch { void* addr; BYTE orig[16]; SIZE_T size; bool active; };
    std::vector<Patch> patches;

    bool PatchMem(void* addr, const BYTE* newBytes, SIZE_T size) {
        Patch p;
        p.addr = addr;
        p.size = size;
        memcpy(p.orig, addr, size);
        memcpy(p.addr, newBytes, size);
        p.active = true;
        patches.push_back(p);
        return true;
    }

    bool IsValidLocalPlayer(uintptr_t local) {
        if (!local || local < 0x10000) return false;

        // Verify class name
        std::string name = game.GetObjectName(local);
        bool isCharacterClass = (name.find("Character") != std::string::npos ||
                                 name.find("Pirate") != std::string::npos ||
                                 name.find("Player") != std::string::npos);
        if (!isCharacterClass) return false;

        // Lobby/Menu support: skip health check if in lobby (Team == -1) or class contains "Menu"
        if (game.localTeamID == -1 || name.find("Menu") != std::string::npos) {
            return true;
        }

        // Gameplay: verify actor is alive and healthy to prevent spectator crashes
        return SafeCheckHealth(local, ue4_offsets::Health);
    }

public:
    FeaturesConfig cfg;

    FeatureManager(GameReader& g) : game(g), hasSavedPos(false) {}

    void ApplyAll() {
        uintptr_t local = game.localPlayerPtr;
        if (!IsValidLocalPlayer(local)) return;

        __try {
            if (cfg.godMode)       ApplyGodMode(local);
            if (cfg.unlimitedRes)  ApplyUnlimitedRes(local);
            if (cfg.speedHack)     ApplySpeed(local, cfg.speedMult);
            if (cfg.noRecoil)      ApplyNoRecoil(local);
            if (cfg.noSpread)      ApplyNoSpread(local);
            if (cfg.flyHack)       ApplyFly(local);
            if (cfg.rapidFire)     ApplyRapidFire(local);
            if (cfg.teleportSave)  { SavePosition(local); cfg.teleportSave = false; }
            if (cfg.teleportLoad)  { LoadPosition(local); cfg.teleportLoad = false; }
        } __except(EXCEPTION_EXECUTE_HANDLER) {}
    }

    void ApplyGodMode(uintptr_t local) {
        game.SafeWriteVal<int32_t>(local + ue4_offsets::Health, 9999);
        game.SafeWriteVal<int32_t>(local + ue4_offsets::MaxHealth, 9999);
    }

    void ApplyUnlimitedRes(uintptr_t local) {
        uintptr_t weapon = GetCurrentWeapon(local);
        if (weapon) {
            game.SafeWriteVal<int32_t>(weapon + ue4_offsets::Ammo, 999);
            game.SafeWriteVal<int32_t>(weapon + ue4_offsets::AmmoReserve, 999);
        }
    }

    void ApplySpeed(uintptr_t local, float mult) {
        uintptr_t charMove = game.SafeReadVal<uintptr_t>(local + ue4_offsets::CharacterMovement);
        if (charMove) {
            float baseSpeed = 450.f; // default UE4 walk speed
            game.SafeWriteVal<float>(charMove + ue4_offsets::MaxWalkSpeed, baseSpeed * mult);
        }
    }

    void ApplyNoRecoil(uintptr_t local) {
        // No direct weapon recoil fields in this version of the SDK.
    }

    void ApplyNoSpread(uintptr_t local) {
        game.SafeWriteVal<float>(local + ue4_offsets::Spread, 0.f);
    }

    void ApplyFly(uintptr_t local) {
        uintptr_t charMove = game.SafeReadVal<uintptr_t>(local + ue4_offsets::CharacterMovement);
        if (charMove) {
            // MovementMode = 5 (Flying)
            game.SafeWriteVal<uint8_t>(charMove + ue4_offsets::MovementMode, 5);
            game.SafeWriteVal<float>(charMove + ue4_offsets::MaxFlySpeed, cfg.flySpeed);
            game.SafeWriteVal<float>(charMove + ue4_offsets::GravityScale, 0.f);
        }

        uintptr_t rc = game.SafeReadVal<uintptr_t>(local + ue4_offsets::RootComponent);
        if (!rc) return;

        // WASD + Space/Ctrl flight control
        FVector pos = game.SafeReadVal<FVector>(rc + ue4_offsets::RelativeLocation);
        float speed = cfg.flySpeed * 0.001f;
        if (GetAsyncKeyState('W') & 0x8000) pos.X += speed;
        if (GetAsyncKeyState('S') & 0x8000) pos.X -= speed;
        if (GetAsyncKeyState('A') & 0x8000) pos.Y += speed;
        if (GetAsyncKeyState('D') & 0x8000) pos.Y -= speed;
        if (GetAsyncKeyState(VK_SPACE) & 0x8000) pos.Z += speed;
        if (GetAsyncKeyState(VK_CONTROL) & 0x8000) pos.Z -= speed;

        game.SafeWriteVal<FVector>(rc + ue4_offsets::RelativeLocation, pos);
    }

    void ApplyRapidFire(uintptr_t local) {
        uintptr_t weapon = GetCurrentWeapon(local);
        if (weapon)
            game.SafeWriteVal<float>(weapon + ue4_offsets::FireRate, 0.001f);
    }

    void SavePosition(uintptr_t local) {
        uintptr_t rc = game.SafeReadVal<uintptr_t>(local + ue4_offsets::RootComponent);
        if (rc) {
            savedPos = game.SafeReadVal<FVector>(rc + ue4_offsets::RelativeLocation);
            hasSavedPos = true;
        }
    }

    void LoadPosition(uintptr_t local) {
        if (!hasSavedPos) return;
        uintptr_t rc = game.SafeReadVal<uintptr_t>(local + ue4_offsets::RootComponent);
        if (rc)
            game.SafeWriteVal<FVector>(rc + ue4_offsets::RelativeLocation, savedPos);
    }

    void RestoreAll() {
        for (auto& p : patches) {
            if (p.active)
                memcpy(p.addr, p.orig, p.size);
        }
        patches.clear();
    }
};
