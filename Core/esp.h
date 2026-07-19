#pragma once
#include "game.h"
#include "renderer.h"
#include "imgui.h"
#include <string>
#include <cstdio>

struct EspConfig {
    bool  enabled        = true;
    bool  box2D          = true;
    bool  cornerBox      = true;
    bool  skeleton       = true;
    bool  healthBar      = true;
    bool  playerNames    = true;
    bool  playerDistance = true;
    bool  snaplines      = false;
    bool  headDot        = true;
    bool  visibleOnly    = false;  // sadece görünen düşmanlar
    float maxDistance    = 500.f; // metre

    // ── Item ESP ──────────────────────────────────────────────────
    bool  itemsEnabled   = true;   // tüm item ESP anahtarı
    bool  showWeapons    = true;   // silah pickup'ları
    bool  showChests     = true;   // loot sandıkları
    bool  showAmmo       = true;   // mermi kutuları
    bool  showItems      = true;   // genel itemler
    bool  showShips      = false;  // gemiler
    bool  itemDistance   = true;   // item mesafe etiketi
    float itemMaxDist    = 150.f;  // item ESP max mesafe (m)

    // Colors
    float clrEnemy[4]       = { 1.0f, 0.0f, 0.0f, 1.0f };  // Red
    float clrEnemyVis[4]    = { 1.0f, 1.0f, 0.0f, 1.0f };  // Yellow (visible)
    float clrFriendly[4]    = { 0.0f, 1.0f, 0.0f, 1.0f };  // Green
    float clrNPC[4]         = { 1.0f, 0.0f, 1.0f, 1.0f };  // Magenta
    float clrLocal[4]       = { 0.0f, 0.5f, 1.0f, 1.0f };  // Blue
    float clrText[4]        = { 1.0f, 1.0f, 1.0f, 1.0f };  // White
    float clrSkeleton[4]    = { 1.0f, 1.0f, 1.0f, 1.0f };  // White
    // Item colors
    float clrWeapon[4]      = { 1.0f, 0.85f, 0.0f,  1.0f };  // Gold
    float clrChest[4]       = { 0.0f, 0.85f, 1.0f,  1.0f };  // Cyan
    float clrAmmo[4]        = { 1.0f, 0.5f,  0.0f,  1.0f };  // Orange
    float clrItem[4]        = { 0.6f, 1.0f,  0.6f,  1.0f };  // Light Green
    float clrShip[4]        = { 0.7f, 0.7f,  1.0f,  1.0f };  // Lavender
};

#include "aimbot.h"

class EspRenderer {
    GameReader& game;
public:
    EspConfig cfg;
    Aimbot*   aimbot = nullptr;
    int       lastPlayers = 0;
    int       lastDrawn = 0;

    EspRenderer(GameReader& g) : game(g), aimbot(nullptr) {}

    void Render(int screenW, int screenH) {
        auto* dl = ImGui::GetForegroundDrawList();

        // ── Durum göstergesi (küçük ve şeffaf) ────────────────────────
        char diag[128];
        if (game.isInGame) {
            snprintf(diag, sizeof(diag), "GP | pl=%d fov=%.0f",
                     game.playerCount, game.cameraFOV);
            dl->AddText({10, 10}, ImGui::ColorConvertFloat4ToU32({1,1,1,0.35f}), diag);
        } else {
            dl->AddText({10, 10}, ImGui::ColorConvertFloat4ToU32({1,0.6f,0,0.5f}),
                        "GP | Waiting for match...");
        }

        // Oyun dışındayken hiçbir şey çizme
        if (!game.isInGame) {
            lastPlayers = 0;
            lastDrawn = 0;
            return;
        }

        auto players = game.GetPlayers();
        lastPlayers = (int)players.size();
        lastDrawn = 0;

        // Draw FOV circle if aimbot is enabled
        if (aimbot && aimbot->cfg.enabled) {
            float center_x = screenW / 2.f;
            float center_y = screenH / 2.f;
            float fovRadius = (aimbot->cfg.fov / 90.f) * center_x;
            dl->AddCircle({center_x, center_y}, fovRadius, ImGui::ColorConvertFloat4ToU32({1, 1, 1, 0.4f}), 64, 1.f);
        }

        if (!cfg.enabled && !cfg.itemsEnabled) return;
        if (players.empty()) return;

        for (auto& ent : players) {
            // Item entity'leri bu döngüde işleme — aşağıda ayrı döngü var
            if (ent.kind == EntityKind::Weapon || ent.kind == EntityKind::Chest ||
                ent.kind == EntityKind::Ammo   || ent.kind == EntityKind::Item  ||
                ent.kind == EntityKind::Ship)   continue;

            if (ent.isLocal && game.localTeamID != -1) continue;
            if (cfg.visibleOnly && !ent.isVisible) continue;
            if (!ent.isAlive) continue;

            float distM = ent.distance * 0.01f; // cm → m
            if (distM > cfg.maxDistance) continue;

            FVector2D sPos, sHead;
            bool feetOk = game.ProjectWorldToScreen(ent.position, sPos, screenW, screenH);
            bool headOk = game.ProjectWorldToScreen(ent.headPos, sHead, screenW, screenH);

            if (!feetOk) continue;
            if (!headOk) {
                // T7 fallback: estimate head and clamp boxH (min 8)
                FVector headEst = ent.position + FVector(0, 0, 90.f);
                if (!game.ProjectWorldToScreen(headEst, sHead, screenW, screenH)) {
                    sHead.X = sPos.X;
                    sHead.Y = sPos.Y - 50.f; // fallback
                }
            }

            float boxH = sPos.Y - sHead.Y;
            if (boxH < 8.f) boxH = 8.f;
            float boxW = boxH * 0.45f;
            float x = sHead.X - boxW * 0.5f;
            float y = sHead.Y;

            lastDrawn++;

            // Color selection
            ImVec4 colorVec;
            if (ent.isNPC)
                colorVec = { cfg.clrNPC[0], cfg.clrNPC[1], cfg.clrNPC[2], cfg.clrNPC[3] };
            else if (ent.isEnemy && ent.isVisible)
                colorVec = { cfg.clrEnemyVis[0], cfg.clrEnemyVis[1], cfg.clrEnemyVis[2], cfg.clrEnemyVis[3] };
            else if (ent.isEnemy)
                colorVec = { cfg.clrEnemy[0], cfg.clrEnemy[1], cfg.clrEnemy[2], cfg.clrEnemy[3] };
            else
                colorVec = { cfg.clrFriendly[0], cfg.clrFriendly[1], cfg.clrFriendly[2], cfg.clrFriendly[3] };

            uint32_t col = ImGui::ColorConvertFloat4ToU32(colorVec);

            // Box
            if (cfg.box2D) {
                if (cfg.cornerBox)
                    Renderer::DrawCornerBox(dl, x, y, boxW, boxH, col, 1.5f);
                else
                    Renderer::DrawBox(dl, x, y, boxW, boxH, col, 1.5f);
            }

            // Health bar
            if (cfg.healthBar) {
                float ratio = ent.maxHealth > 0 ? ent.health / ent.maxHealth : 0;
                Renderer::DrawHealthBar(dl, x, y, boxH, ratio);
            }

            // Skeleton
            if (cfg.skeleton) {
                FVector2D sHeadBone, sChestBone, sPelvisBone;
                bool bHeadOk = game.ProjectWorldToScreen(ent.boneHead, sHeadBone, screenW, screenH);
                bool bChestOk = game.ProjectWorldToScreen(ent.boneChest, sChestBone, screenW, screenH);
                bool bPelvisOk = game.ProjectWorldToScreen(ent.bonePelvis, sPelvisBone, screenW, screenH);

                if (bHeadOk && bChestOk && bPelvisOk && !ent.boneHead.IsZero()) {
                    Renderer::DrawLine(dl, sHeadBone.X, sHeadBone.Y, sChestBone.X, sChestBone.Y, col, 1.5f);
                    Renderer::DrawLine(dl, sChestBone.X, sChestBone.Y, sPelvisBone.X, sPelvisBone.Y, col, 1.5f);
                    Renderer::DrawCircle(dl, sHeadBone.X, sHeadBone.Y, 5.f, col, 1.5f);
                } else {
                    // Fallback estimated skeleton
                    FVector2D sHeadEst, sChestEst, sPelvisEst;
                    FVector headEst = ent.position + FVector(0, 0, 90.f);
                    FVector chestEst = ent.position + FVector(0, 0, 45.f);
                    FVector pelvisEst = ent.position;
                    if (game.ProjectWorldToScreen(headEst, sHeadEst, screenW, screenH) &&
                        game.ProjectWorldToScreen(chestEst, sChestEst, screenW, screenH) &&
                        game.ProjectWorldToScreen(pelvisEst, sPelvisEst, screenW, screenH)) {
                        Renderer::DrawLine(dl, sHeadEst.X, sHeadEst.Y, sChestEst.X, sChestEst.Y, col, 1.5f);
                        Renderer::DrawLine(dl, sChestEst.X, sChestEst.Y, sPelvisEst.X, sPelvisEst.Y, col, 1.5f);
                        Renderer::DrawCircle(dl, sHeadEst.X, sHeadEst.Y, 5.f, col, 1.5f);
                    }
                }
            }

            // Snapline
            if (cfg.snaplines) {
                Renderer::DrawLine(dl, screenW * 0.5f, (float)screenH,
                                   sPos.X, sPos.Y, col, 1.f);
            }

            // Head dot
            if (cfg.headDot) {
                Renderer::DrawCircle(dl, sHead.X, sHead.Y, 2.5f, col, 2.f);
            }

            // Name + Distance
            float textY = y - 14;
            uint32_t textCol = ImGui::ColorConvertFloat4ToU32(
                { cfg.clrText[0], cfg.clrText[1], cfg.clrText[2], cfg.clrText[3] });

            char buf[128];
            if (cfg.playerNames && !ent.name.empty()) {
                snprintf(buf, sizeof(buf), "%s", ent.name.c_str());
                Renderer::DrawTextShadow(dl, x + boxW * 0.5f, textY, textCol, buf);
                textY -= 14;
            }
            if (cfg.playerDistance) {
                snprintf(buf, sizeof(buf), "%.0fm", distM);
                Renderer::DrawTextShadow(dl, x + boxW * 0.5f, textY, textCol, buf);
            }
        }

        // ── Item / Loot ESP ──────────────────────────────────────────────
        if (cfg.itemsEnabled) {
            for (auto& ent : players) {
                // Sadece item türlerini işle
                bool isItemKind = (ent.kind == EntityKind::Weapon ||
                                   ent.kind == EntityKind::Chest  ||
                                   ent.kind == EntityKind::Ammo   ||
                                   ent.kind == EntityKind::Item   ||
                                   ent.kind == EntityKind::Ship);
                if (!isItemKind) continue;

                // Kategori toggle'ları
                if (ent.kind == EntityKind::Weapon && !cfg.showWeapons) continue;
                if (ent.kind == EntityKind::Chest  && !cfg.showChests)  continue;
                if (ent.kind == EntityKind::Ammo   && !cfg.showAmmo)    continue;
                if (ent.kind == EntityKind::Item   && !cfg.showItems)   continue;
                if (ent.kind == EntityKind::Ship   && !cfg.showShips)   continue;

                float distM = ent.distance * 0.01f;
                if (distM > cfg.itemMaxDist) continue;

                FVector2D sPos;
                if (!game.ProjectWorldToScreen(ent.position, sPos, screenW, screenH)) continue;

                // Renk seç
                float* clr;
                const char* prefix;
                switch (ent.kind) {
                    case EntityKind::Weapon: clr = cfg.clrWeapon; prefix = "[W]"; break;
                    case EntityKind::Chest:  clr = cfg.clrChest;  prefix = "[C]"; break;
                    case EntityKind::Ammo:   clr = cfg.clrAmmo;   prefix = "[A]"; break;
                    case EntityKind::Ship:   clr = cfg.clrShip;   prefix = "[S]"; break;
                    default:                 clr = cfg.clrItem;   prefix = "[I]"; break;
                }
                uint32_t itemCol  = ImGui::ColorConvertFloat4ToU32({clr[0], clr[1], clr[2], clr[3]});
                uint32_t itemColA = ImGui::ColorConvertFloat4ToU32({clr[0], clr[1], clr[2], clr[3] * 0.35f});

                // Elmas (diamond) şekli — 2D ikon
                float r = 6.f;
                ImVec2 top   = {sPos.X,     sPos.Y - r};
                ImVec2 right = {sPos.X + r, sPos.Y    };
                ImVec2 bot   = {sPos.X,     sPos.Y + r};
                ImVec2 left  = {sPos.X - r, sPos.Y    };
                dl->AddQuadFilled(top, right, bot, left, itemColA);
                dl->AddQuad(top, right, bot, left, itemCol, 1.5f);

                // Etiket
                char ibuf[128];
                if (!ent.name.empty() && ent.name != "Item" && ent.name != "Weapon")
                    snprintf(ibuf, sizeof(ibuf), "%s %s", prefix, ent.name.c_str());
                else if (!ent.itemType.empty())
                    snprintf(ibuf, sizeof(ibuf), "%s %s", prefix, ent.itemType.c_str());
                else
                    snprintf(ibuf, sizeof(ibuf), "%s", prefix);

                uint32_t txtCol = ImGui::ColorConvertFloat4ToU32({clr[0], clr[1], clr[2], 1.f});
                Renderer::DrawTextShadow(dl, sPos.X, sPos.Y - r - 14.f, txtCol, ibuf);

                // Mesafe
                if (cfg.itemDistance) {
                    char dbuf[32];
                    snprintf(dbuf, sizeof(dbuf), "%.0fm", distM);
                    Renderer::DrawTextShadow(dl, sPos.X, sPos.Y + r + 2.f,
                        ImGui::ColorConvertFloat4ToU32({1,1,1,0.75f}), dbuf);
                }

                // Sandık tipi için ek satır
                if (ent.kind == EntityKind::Chest && !ent.itemType.empty()) {
                    Renderer::DrawTextShadow(dl, sPos.X, sPos.Y - r - 28.f, itemCol, ent.itemType.c_str());
                }

                lastDrawn++;
            }
        }
    }
};
