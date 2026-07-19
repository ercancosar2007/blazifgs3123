#pragma once
#include "overlay.h"
#include "esp.h"
#include "aimbot.h"
#include "features.h"
#include "config.h"
#include "game.h"
#include "imgui.h"
#include <cstdio>

inline uintptr_t SafeReadUWorld(uintptr_t gworld_addr) {
    __try {
        if (gworld_addr < 0x10000) return 0;
        return *(uintptr_t*)gworld_addr;
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

struct SafeLevelInfo {
    uintptr_t level = 0;
    int32_t count = -1;
    uintptr_t data = 0;
};

inline SafeLevelInfo SafeReadLevelInfo(uintptr_t uworld, uintptr_t PersistentLevel_offset, uintptr_t Actors_offset) {
    SafeLevelInfo info;
    __try {
        if (uworld < 0x10000) return info;
        info.level = *(uintptr_t*)(uworld + PersistentLevel_offset);
        if (info.level > 0x10000) {
            uintptr_t actors_addr = info.level + Actors_offset;
            info.data = *(uintptr_t*)(actors_addr);
            info.count = *(int32_t*)(actors_addr + 8);
        }
    } __except(EXCEPTION_EXECUTE_HANDLER) {}
    return info;
}

class Menu {
    Overlay& overlay;
    EspRenderer& esp;
    Aimbot& aimbot;
    FeatureManager& features;
    GameReader& game;
    Config& config;

    bool visible = false;
    int activeTab = 0;

    // Accent color
    float accent[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

public:
    Menu(Overlay& o, EspRenderer& e, Aimbot& a, FeatureManager& f, GameReader& g, Config& c)
        : overlay(o), esp(e), aimbot(a), features(f), game(g), config(c) {}

    void Toggle() { visible = !visible; }
    bool IsOpen() const { return visible; }

    void Render() {
        // INSERT toggle
        if (GetAsyncKeyState(VK_INSERT) & 0x0001) {
            visible = !visible;
            if (!visible) {
                config.Save();
                overlay.SetClickable(false);
            }
        }
        if (!visible) return;

        overlay.SetClickable(true);

        ImVec4 ac(accent[0], accent[1], accent[2], accent[3]);
        ImGui::PushStyleColor(ImGuiCol_CheckMark, ac);
        ImGui::PushStyleColor(ImGuiCol_SliderGrab, ac);
        ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, ImVec4(ac.x*1.3f, ac.y*1.3f, ac.z*1.3f, ac.w));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ac);
        ImGui::PushStyleColor(ImGuiCol_HeaderActive, ac);

        ImGui::SetNextWindowSize({600, 440}, ImGuiCond_Once);
        ImGui::Begin("GHOST PROTOCOL v3.0 | Blazing Sails", &visible,
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar);

        // ── Sol Sidebar ────────────────────────────────────────────
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0, 3});
        ImGui::BeginChild("##sidebar", {130, 0}, true, ImGuiWindowFlags_NoScrollbar);

        const char* tabs[] = {"Aimbot", "Visuals", "Features", "Colors", "Config"};
        ImGui::Spacing(); ImGui::Spacing();
        for (int i = 0; i < 5; i++) {
            bool sel = (activeTab == i);
            if (sel) {
                ImGui::PushStyleColor(ImGuiCol_Button, {0.18f,0.18f,0.20f,1.f});
                ImGui::PushStyleColor(ImGuiCol_Text, {1.f,1.f,1.f,1.f});
            } else {
                ImGui::PushStyleColor(ImGuiCol_Button, {0.08f,0.08f,0.09f,0.f});
                ImGui::PushStyleColor(ImGuiCol_Text, {0.55f,0.55f,0.58f,1.f});
            }
            if (ImGui::Button(tabs[i], {-1, 38}))
                activeTab = i;
            if (sel) {
                auto rmin = ImGui::GetItemRectMin();
                auto rmax = ImGui::GetItemRectMax();
                ImGui::GetWindowDrawList()->AddRectFilled(
                    {rmin.x, rmin.y+4}, {rmin.x+3, rmax.y-4},
                    ImGui::ColorConvertFloat4ToU32(ac), 2.f);
            }
            ImGui::PopStyleColor(2);
        }
        ImGui::SetCursorPosY(ImGui::GetWindowHeight() - 25);
        ImGui::TextColored({0.35f,0.35f,0.38f,1.f}, "  v3.0");
        ImGui::EndChild();
        ImGui::PopStyleVar();

        ImGui::SameLine();

        // ── İçerik ────────────────────────────────────────────────
        ImGui::BeginChild("##content", {0, 0}, true);

        auto Section = [&](const char* title) {
            auto* dl = ImGui::GetWindowDrawList();
            ImVec2 cp = ImGui::GetCursorScreenPos();
            dl->AddCircleFilled({cp.x+5, cp.y+10}, 4.f, ImGui::ColorConvertFloat4ToU32(ac));
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 16);
            ImGui::TextColored({0.85f,0.85f,0.88f,1.f}, "%s", title);
            ImGui::Spacing();
        };

        // ── TAB 0: AIMBOT ──────────────────────────────────────────
        if (activeTab == 0) {
            Section("Aimbot");
            ImGui::Checkbox("Enable Aimbot", &aimbot.cfg.enabled);
            ImGui::SliderFloat("FOV", &aimbot.cfg.fov, 5.f, 360.f, "%.0f°");
            ImGui::SliderFloat("Smooth", &aimbot.cfg.smooth, 1.f, 20.f, "%.1f");
            const char* bones[] = {"Head", "Chest", "Pelvis"};
            ImGui::Combo("Target Bone", &aimbot.cfg.targetBone, bones, 3);
            ImGui::Checkbox("Visibility Check", &aimbot.cfg.visibleCheck);
            ImGui::Checkbox("Target Lock", &aimbot.cfg.targetLock);
            ImGui::Text("Hotkey: Right Mouse Button");
        }
        // ── TAB 1: VISUALS ─────────────────────────────────────────
        else if (activeTab == 1) {
            Section("ESP");
            ImGui::Checkbox("Master Enable", &esp.cfg.enabled);
            ImGui::Separator();
            float cw = ImGui::GetContentRegionAvail().x * 0.5f;
            ImGui::Checkbox("2D Box", &esp.cfg.box2D);
            ImGui::SameLine(cw); ImGui::Checkbox("Corner Box", &esp.cfg.cornerBox);
            ImGui::Checkbox("Health Bar", &esp.cfg.healthBar);
            ImGui::SameLine(cw); ImGui::Checkbox("Skeleton", &esp.cfg.skeleton);
            ImGui::Checkbox("Player Names", &esp.cfg.playerNames);
            ImGui::SameLine(cw); ImGui::Checkbox("Distance", &esp.cfg.playerDistance);
            ImGui::Checkbox("Snaplines", &esp.cfg.snaplines);
            ImGui::SameLine(cw); ImGui::Checkbox("Head Dot", &esp.cfg.headDot);
            ImGui::Checkbox("Visible Only", &esp.cfg.visibleOnly);
            ImGui::Separator();
            Section("Range");
            ImGui::SliderFloat("Max Distance", &esp.cfg.maxDistance, 50.f, 1000.f, "%.0fm");
            ImGui::Separator();
            // ── Item ESP ───────────────────────────────────────────
            Section("Item ESP");
            ImGui::Checkbox("Item ESP Master", &esp.cfg.itemsEnabled);
            if (esp.cfg.itemsEnabled) {
                ImGui::Separator();
                float cw2 = ImGui::GetContentRegionAvail().x * 0.5f;
                ImGui::Checkbox("Weapons",  &esp.cfg.showWeapons);
                ImGui::SameLine(cw2); ImGui::Checkbox("Chests", &esp.cfg.showChests);
                ImGui::Checkbox("Ammo",     &esp.cfg.showAmmo);
                ImGui::SameLine(cw2); ImGui::Checkbox("Items",  &esp.cfg.showItems);
                ImGui::Checkbox("Ships",    &esp.cfg.showShips);
                ImGui::SameLine(cw2); ImGui::Checkbox("Item Distance", &esp.cfg.itemDistance);
                ImGui::SliderFloat("Item Max Dist", &esp.cfg.itemMaxDist, 20.f, 500.f, "%.0fm");
            }
            ImGui::Separator();
            ImGui::Text("Live players: %d | Drawn: %d", esp.lastPlayers, esp.lastDrawn);
        }
        // ── TAB 2: FEATURES ──────────────────────────────────────
        else if (activeTab == 2) {
            Section("Game Features");
            ImGui::Checkbox("Damage Resistance Analysis", &features.cfg.godMode);
            ImGui::Checkbox("Resource Management Study", &features.cfg.unlimitedRes);
            ImGui::Checkbox("Movement Speed Analysis", &features.cfg.speedHack);
            ImGui::Checkbox("Recoil Pattern Analysis", &features.cfg.noRecoil);
            ImGui::Checkbox("Spread Pattern Analysis", &features.cfg.noSpread);
            ImGui::Checkbox("Flight State Research", &features.cfg.flyHack);
            ImGui::Checkbox("Fire Rate Analysis", &features.cfg.rapidFire);
            ImGui::Separator();
            if (features.cfg.speedHack)
                ImGui::SliderFloat("Speed Multiplier", &features.cfg.speedMult, 1.f, 10.f, "%.1fx");
            if (features.cfg.flyHack)
                ImGui::SliderFloat("Fly Speed", &features.cfg.flySpeed, 100.f, 2000.f, "%.0f");
            ImGui::Separator();
            Section("Position Manipulation Research");
            if (ImGui::Button("Save Position [F9]", {-1, 30}))
                features.cfg.teleportSave = true;
            if (ImGui::Button("Load Position [F10]", {-1, 30}))
                features.cfg.teleportLoad = true;
        }
        // ── TAB 3: COLORS ─────────────────────────────────────────
        else if (activeTab == 3) {
            Section("ESP Colors");
            auto ColorRow = [](const char* label, float* c) {
                auto* dl = ImGui::GetWindowDrawList();
                ImVec2 cp = ImGui::GetCursorScreenPos();
                float sz = ImGui::GetFrameHeight() - 4;
                dl->AddRectFilled({cp.x, cp.y+2}, {cp.x+sz, cp.y+2+sz},
                    ImGui::ColorConvertFloat4ToU32({c[0],c[1],c[2],c[3]}), 3.f);
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + sz + 8);
                ImGui::Text("%s", label);
                ImGui::SameLine(200);
                char id[32]; snprintf(id, 32, "##%s", label);
                ImGui::ColorEdit4(id, c, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar);
            };
            ColorRow("Enemy", esp.cfg.clrEnemy);
            ColorRow("Enemy (Visible)", esp.cfg.clrEnemyVis);
            ColorRow("Friendly", esp.cfg.clrFriendly);
            ColorRow("NPC", esp.cfg.clrNPC);
            ColorRow("Local", esp.cfg.clrLocal);
            ColorRow("Text", esp.cfg.clrText);
            ImGui::Separator();
            Section("Item Colors");
            ColorRow("Weapon Pickup", esp.cfg.clrWeapon);
            ColorRow("Chest",         esp.cfg.clrChest);
            ColorRow("Ammo Box",       esp.cfg.clrAmmo);
            ColorRow("Item",           esp.cfg.clrItem);
            ColorRow("Ship",           esp.cfg.clrShip);
            ImGui::Separator();
            Section("Interface");
            ImGui::ColorEdit4("Accent", accent, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar);
        }
        // ── TAB 4: CONFIG ─────────────────────────────────────────
        else if (activeTab == 4) {
            Section("Configuration");
            ImGui::Text("Config File: ghost_config.ini");
            ImGui::Spacing();
            if (ImGui::Button("Save Config", {-1, 35}))
                SaveAllConfig();
            if (ImGui::Button("Load Config", {-1, 35}))
                LoadAllConfig();
            ImGui::Separator();
            Section("Diagnostics");
            uintptr_t base = (uintptr_t)GetModuleHandleW(NULL);
            ImGui::Text("Base Address: 0x%llX", base);
            
            // Print active pointers chosen
            ImGui::Text("Active GWorld ptr: 0x%llX", offsets::GWorld);
            ImGui::Text("Active UWorld*:    0x%llX", SafeReadUWorld(offsets::GWorld));
            ImGui::Text("Active GNames ptr: 0x%llX", offsets::GNames);
            ImGui::Text("Active GObjects:   0x%llX", offsets::GObjects);
            
            ImGui::Separator();
            ImGui::Text("Active FNamePool:     0x%llX", game.fnamepool);

            ImGui::Separator();
            // Locked component / camera data (T14)
            ImGui::Text("Locked RootComp Off:  0x%llX", game.lockedRootOff);
            ImGui::Text("Locked CtW Off:       0x%llX", game.lockedCtWOff);
            ImGui::Text("Locked RelLoc Off:    0x%llX", game.lockedRelLocOff);
            ImGui::Text("Position Mode:        %d", game.posMode);
            ImGui::Text("Locked CamCache Off:  0x%llX", game.lockedCameraCacheOff);
            ImGui::Text("Locked Camera POV:    0x%llX", game.lockedCameraPOVOff);

            ImGui::Separator();
            // Counts (T14)
            ImGui::Text("W2S Pass Count:       %d", game.w2sPassCount);
            ImGui::Text("Entities (Actors):    %d", game.totalEntityCount);
            ImGui::Text("Players (HUD Strip):  %d", game.playerCount);
            
            auto pl = game.GetPlayers();
            if (!pl.empty()) {
                ImGui::Separator();
                Section("First 10 Accepted Entities (T14):");
                int limit = (std::min)((int)pl.size(), 10);
                for (int i = 0; i < limit; i++) {
                    uintptr_t actor = pl[i].ptr;
                    uintptr_t cls = game.SafeReadVal<uintptr_t>(actor + 0x10);
                    uint32_t clsNameIdx = game.SafeReadVal<uint32_t>(cls + 0x18);
                    uint32_t objNameIdx = game.SafeReadVal<uint32_t>(actor + 0x18);
                    
                    ImGui::Text("[%d] Actor: 0x%llX | Cls: 0x%llX", i, actor, cls);
                    ImGui::Text("    ClsIdx: %u ('%s') | ObjIdx: %u ('%s')", 
                                clsNameIdx, game.GetClassName(actor).c_str(), 
                                objNameIdx, game.GetObjectName(actor).c_str());
                }
            }
            ImGui::Separator();
            Section("Game Info");
            ImGui::Text("Entities: %d", game.totalEntityCount);
            ImGui::Text("Players:  %d", game.playerCount);
            ImGui::Text("Local:    0x%llX", game.localPlayerPtr);
            ImGui::Text("Team:     %d", game.localTeamID);
            const EntityData* lp = nullptr;
            for (auto& p : pl) if (p.isLocal) { lp = &p; break; }
            if (lp) {
                ImGui::Text("Name:  %s", lp->name.c_str());
                ImGui::Text("HP:    %.0f/%.0f", lp->health, lp->maxHealth);
                ImGui::Text("Pos:   %.0f,%.0f,%.0f", lp->position.X, lp->position.Y, lp->position.Z);
            }
        }

        ImGui::EndChild();
        ImGui::End();
        ImGui::PopStyleColor(5);
    }

    void SaveAllConfig() {
        config.SetBool("aimbot.enabled", aimbot.cfg.enabled);
        config.SetFloat("aimbot.fov", aimbot.cfg.fov);
        config.SetFloat("aimbot.smooth", aimbot.cfg.smooth);
        config.SetInt("aimbot.bone", aimbot.cfg.targetBone);
        config.SetBool("aimbot.vischeck", aimbot.cfg.visibleCheck);
        config.SetBool("aimbot.lock", aimbot.cfg.targetLock);

        config.SetBool("esp.enabled", esp.cfg.enabled);
        config.SetBool("esp.box2d", esp.cfg.box2D);
        config.SetBool("esp.corner", esp.cfg.cornerBox);
        config.SetBool("esp.health", esp.cfg.healthBar);
        config.SetBool("esp.skeleton", esp.cfg.skeleton);
        config.SetBool("esp.names", esp.cfg.playerNames);
        config.SetBool("esp.distance", esp.cfg.playerDistance);
        config.SetBool("esp.snaplines", esp.cfg.snaplines);
        config.SetBool("esp.headdot", esp.cfg.headDot);
        config.SetBool("esp.visibleonly", esp.cfg.visibleOnly);
        config.SetFloat("esp.maxdist", esp.cfg.maxDistance);

        config.SetBool("feat.god", features.cfg.godMode);
        config.SetBool("feat.res", features.cfg.unlimitedRes);
        config.SetBool("feat.speed", features.cfg.speedHack);
        config.SetBool("feat.norecoil", features.cfg.noRecoil);
        config.SetBool("feat.nospread", features.cfg.noSpread);
        config.SetBool("feat.fly", features.cfg.flyHack);
        config.SetBool("feat.rapidfire", features.cfg.rapidFire);
        config.SetFloat("feat.speedmult", features.cfg.speedMult);

        config.Save();
    }

    void LoadAllConfig() {
        config.Load();
        aimbot.cfg.enabled       = config.GetBool("aimbot.enabled", true);
        aimbot.cfg.fov           = config.GetFloat("aimbot.fov", 90.f);
        aimbot.cfg.smooth        = config.GetFloat("aimbot.smooth", 3.f);
        aimbot.cfg.targetBone    = config.GetInt("aimbot.bone", 0);
        aimbot.cfg.visibleCheck  = config.GetBool("aimbot.vischeck", true);
        aimbot.cfg.targetLock    = config.GetBool("aimbot.lock", true);

        esp.cfg.enabled       = config.GetBool("esp.enabled", true);
        esp.cfg.box2D         = config.GetBool("esp.box2d", true);
        esp.cfg.cornerBox     = config.GetBool("esp.corner", true);
        esp.cfg.healthBar     = config.GetBool("esp.health", true);
        esp.cfg.skeleton      = config.GetBool("esp.skeleton", true);
        esp.cfg.playerNames   = config.GetBool("esp.names", true);
        esp.cfg.playerDistance= config.GetBool("esp.distance", true);
        esp.cfg.snaplines     = config.GetBool("esp.snaplines", false);
        esp.cfg.headDot       = config.GetBool("esp.headdot", true);
        esp.cfg.visibleOnly   = config.GetBool("esp.visibleonly", false);
        esp.cfg.maxDistance   = config.GetFloat("esp.maxdist", 500.f);

        features.cfg.godMode      = config.GetBool("feat.god", false);
        features.cfg.unlimitedRes = config.GetBool("feat.res", false);
        features.cfg.speedHack    = config.GetBool("feat.speed", false);
        features.cfg.noRecoil     = config.GetBool("feat.norecoil", false);
        features.cfg.noSpread     = config.GetBool("feat.nospread", false);
        features.cfg.flyHack      = config.GetBool("feat.fly", false);
        features.cfg.rapidFire    = config.GetBool("feat.rapidfire", false);
        features.cfg.speedMult    = config.GetFloat("feat.speedmult", 3.f);
    }
};
