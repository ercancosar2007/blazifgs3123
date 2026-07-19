#pragma once
#include "game.h"
#include "sdk.h"
#include <cmath>
#include <algorithm>

struct AimbotConfig {
    bool  enabled       = true;
    float fov           = 90.f;    // derece
    float smooth        = 3.f;     // 1=instant, 10=yavaş
    int   targetBone    = 0;       // 0=head, 1=chest, 2=pelvis
    bool  visibleCheck  = true;
    bool  targetLock    = true;    // aynı hedefe kilitlen
    int   hotkey        = VK_RBUTTON; // sağ tık = aim
};

class Aimbot {
    GameReader& game;
    uintptr_t   lockedTarget = 0;

public:
    AimbotConfig cfg;

    Aimbot(GameReader& g) : game(g) {}

    void Run(int sw, int sh) {
        if (!cfg.enabled) return;
        if (!(GetAsyncKeyState(cfg.hotkey) & 0x8000)) {
            lockedTarget = 0;
            return;
        }

        auto players = game.GetPlayers();
        if (players.empty()) return;

        // Local player kontrolü
        const EntityData* localPl = nullptr;
        for (auto& p : players)
            if (p.isLocal) { localPl = &p; break; }
        if (!localPl) return;

        float center_x = sw / 2.f;
        float center_y = sh / 2.f;

        // Hedef seç
        const EntityData* target = nullptr;
        float bestScore = 999999.f;

        if (cfg.targetLock && lockedTarget) {
            // Kilitli hedefi kontrol et
            for (auto& p : players) {
                if (p.ptr == lockedTarget && p.isEnemy && p.isAlive) {
                    FVector2D screen;
                    FVector targetBonePos = GetBonePos(p);
                    if (game.ProjectWorldToScreen(targetBonePos, screen, sw, sh)) {
                        target = &p;
                        break;
                    }
                }
            }
            if (!target) lockedTarget = 0;
        }

        if (!target) {
            for (auto& p : players) {
                if (!p.isEnemy || !p.isAlive) continue;
                if (cfg.visibleCheck && !p.isVisible) continue;

                FVector bone = GetBonePos(p);
                FVector2D screen;
                if (!game.ProjectWorldToScreen(bone, screen, sw, sh))
                    continue;

                // Ekran merkezine uzaklık
                float dx = screen.X - center_x;
                float dy = screen.Y - center_y;
                float distFromCenter = sqrtf(dx*dx + dy*dy);

                // FOV check
                float fovRadius = (cfg.fov / 90.f) * center_x;
                if (distFromCenter > fovRadius) continue;

                float score = distFromCenter;
                if (score < bestScore) {
                    bestScore = score;
                    target = &p;
                }
            }
            if (target && cfg.targetLock)
                lockedTarget = target->ptr;
        }

        if (!target) return;

        // Aim uygula
        FVector bone = GetBonePos(*target);
        FVector2D screen;
        if (!game.ProjectWorldToScreen(bone, screen, sw, sh))
            return;

        float dx = screen.X - center_x;
        float dy = screen.Y - center_y;

        // Smoothing
        dx /= cfg.smooth;
        dy /= cfg.smooth;

        // Mouse move
        mouse_event(MOUSEEVENTF_MOVE, (DWORD)dx, (DWORD)dy, 0, 0);
    }

private:
    FVector GetBonePos(const EntityData& ent) {
        FVector bone;
        switch (cfg.targetBone) {
        case 0:  bone = ent.boneHead; break;
        case 1:  bone = ent.boneChest; break;
        case 2:  bone = ent.bonePelvis; break;
        default: bone = ent.boneHead; break;
        }
        if (bone.IsZero()) {
            bone = ent.headPos.IsZero() ? ent.position : ent.headPos;
        }
        return bone;
    }
};
