#pragma once
#include "sdk.h"
#include "offsets.h"
#include "scanner.h"
#include <vector>
#include <unordered_map>
#include <mutex>
#include <shared_mutex>
#include <algorithm>
#include <cctype>
#include <fstream>
#include <cmath>

// ── Entity veri yapısı (render için) ───────────────────────────────
enum class EntityKind : uint8_t {
    Player  = 0,   // gerçek oyuncu
    NPC     = 1,   // bot / AI
    Weapon  = 2,   // silah pickup
    Item    = 3,   // genel item pickup
    Chest   = 4,   // sandık
    Ammo    = 5,   // mermi kutusu
    Ship    = 6,   // gemi
    Unknown = 7
};

struct EntityData {
    uintptr_t    ptr         = 0;
    FVector      position    = {};
    FVector      headPos     = {};
    FVector      feetPos     = {};
    FVector      boneHead    = {};
    FVector      boneChest   = {};
    FVector      bonePelvis  = {};
    float        health      = 0.f;
    float        maxHealth   = 100.f;
    float        distance    = 0.f;
    std::string  name;
    std::wstring wname;
    int32_t      teamID      = -1;
    bool         isAlive     = false;
    bool         isLocal     = false;
    bool         isNPC       = false;
    bool         isEnemy     = false;
    bool         isVisible   = false;  // visibility check
    EntityKind   kind        = EntityKind::Unknown;
    // Item/loot specific
    int32_t      itemAmount  = 0;      // stack miktarı
    std::string  itemType;             // sandık tipi veya silah ismi
};

class GameReader {
public:
    uintptr_t fnamepool = 0;
private:
    mutable std::unordered_map<uint32_t, std::string> nameCache;
    mutable std::shared_mutex playerMutex;
    std::vector<EntityData> players;
    mutable std::mutex cacheMutex;

public:
    bool SafeRead(uintptr_t addr, void* dest, size_t size) const {
        if (addr < 0x10000 || addr > 0x7FFFFFFFFFFFULL) return false;
        SIZE_T bytesRead = 0;
        BOOL success = ReadProcessMemory(GetCurrentProcess(), (LPCVOID)addr, dest, size, &bytesRead);
        return success && (bytesRead == size);
    }

    template<typename T>
    T SafeReadVal(uintptr_t addr, T fallback = T()) const {
        T val = fallback;
        SafeRead(addr, &val, sizeof(T));
        return val;
    }

    bool SafeWrite(uintptr_t addr, const void* src, size_t size) const {
        if (addr < 0x10000 || addr > 0x7FFFFFFFFFFFULL) return false;
        SIZE_T bytesWritten = 0;
        BOOL success = WriteProcessMemory(GetCurrentProcess(), (LPVOID)addr, src, size, &bytesWritten);
        return success && (bytesWritten == size);
    }

    template<typename T>
    bool SafeWriteVal(uintptr_t addr, T val) const {
        return SafeWrite(addr, &val, sizeof(T));
    }

public:
    FVector    cameraLocation   = {};
    FRotator   cameraRotation   = {};
    float      cameraFOV        = 90.f;
    FMatrix    viewProjectionMatrix = {};
    int        totalEntityCount = 0;
    int        playerCount      = 0;
    uintptr_t  localPlayerPtr   = 0;
    bool       localPlayerIsProximity = false;
    int32_t    localTeamID      = -1;
    bool       isInGame         = false;  // true when we have a real pawn from GameInstance chain

    uintptr_t  lockedRootOff    = 0;
    uintptr_t  lockedCtWOff     = 0;
    uintptr_t  lockedRelLocOff  = 0;
    int        posMode          = 0; // 0=CtW Translation, 1=RelativeLocation
    uintptr_t  lockedCameraCacheOff = 0;
    uintptr_t  lockedCameraPOVOff   = 0;
    mutable int w2sPassCount    = 0;

    // ── Init ─────────────────────────────────────────────────────────
    bool Init() {
        fnamepool = PatternScanner::GetFNamePool();
        if (!fnamepool) return false;
        printf("[Game] FNamePool: 0x%llX\n", fnamepool);
        return true;
    }

    // ── FNamePool → string ───────────────────────────────────────────
    std::string GetName(FName idx) const {
        if (!idx || !fnamepool) return {};
        {
            std::lock_guard<std::mutex> lk(cacheMutex);
            auto it = nameCache.find(idx);
            if (it != nameCache.end()) return it->second;
        }

        uint32_t block  = idx >> 16;
        uint32_t offset = idx & 0xFFFF;
        if (block >= 8192) return {};
        uintptr_t blocksArr = fnamepool + 0x10;
        
        uintptr_t blockPtr = 0;
        if (!SafeRead(blocksArr + (uintptr_t)block * 8, &blockPtr, sizeof(uintptr_t)) || !blockPtr || blockPtr < 0x10000)
            return {};

        uintptr_t entry = blockPtr + (uintptr_t)offset * 2;
        
        uint16_t header = 0;
        if (!SafeRead(entry, &header, sizeof(uint16_t)))
            return {};

        uint16_t len = header >> 6;
        if (len == 0 || len > 128) return {};

        std::string result;
        if (header & 1) { // Wide path
            wchar_t wbuf[128];
            if (!SafeRead(entry + 2, wbuf, len * sizeof(wchar_t)))
                return {};
            char buf[256];
            int sz = WideCharToMultiByte(CP_UTF8, 0, wbuf, len, buf, sizeof(buf), nullptr, nullptr);
            if (sz > 0) {
                result = std::string(buf, sz);
            } else {
                return {};
            }
        } else {
            char buf[128];
            if (!SafeRead(entry + 2, buf, len))
                return {};
            result = std::string(buf, len);
        }

        if (result.empty()) return {};

        // Debug logging of first few resolved names
        static int debugCount = 0;
        if (debugCount < 100) {
            debugCount++;
            printf("[GP_Debug] Raw GetName(%u): '%s'\n", idx, result.c_str());
        }

        // result must be printable; chars only [A-Za-z0-9_]; first char letter or '_'
        if (!std::isalpha((unsigned char)result[0]) && result[0] != '_') return {};
        for (char c : result) {
            if (!std::isalnum((unsigned char)c) && c != '_') return {};
        }

        std::lock_guard<std::mutex> lk(cacheMutex);
        nameCache[idx] = result;
        return result;
    }

    std::wstring GetWideName(FName idx) const {
        std::string s = GetName(idx);
        return std::wstring(s.begin(), s.end());
    }

    // ── GetObjectName — bir UObject'in FName'ini çözümle ─────────────
    std::string GetObjectName(uintptr_t obj) const {
        if (!obj || obj < 0x10000) return {};
        FName idx = 0;
        if (SafeRead(obj + ue4_offsets::NamePrivate, &idx, sizeof(FName))) {
            return GetName(idx);
        }
        return {};
    }

    std::string GetClassName(uintptr_t obj) const {
        uintptr_t cls = SafeReadVal<uintptr_t>(obj + 0x10);
        return GetObjectName(cls);
    }

    private:
    FVector TransformVector(const FTransform& t, const FVector& v) const {
        float qx = t.Rotation.X;
        float qy = t.Rotation.Y;
        float qz = t.Rotation.Z;
        float qw = t.Rotation.W;

        float tx = 2.f * (qy * v.Z - qz * v.Y);
        float ty = 2.f * (qz * v.X - qx * v.Z);
        float tz = 2.f * (qx * v.Y - qy * v.X);

        FVector result;
        result.X = v.X + qw * tx + (qy * tz - qz * ty);
        result.Y = v.Y + qw * ty + (qz * tx - qx * tz);
        result.Z = v.Z + qw * tz + (qx * ty - qy * tx);

        result.X += t.Translation.X;
        result.Y += t.Translation.Y;
        result.Z += t.Translation.Z;
        return result;
    }

    void LogDiagLine(const std::string& filepath, const std::string& line, size_t capLines) const {
        std::vector<std::string> lines;
        std::ifstream in(filepath);
        if (in.is_open()) {
            std::string l;
            while (std::getline(in, l)) {
                lines.push_back(l);
            }
            in.close();
        }
        lines.push_back(line);
        if (lines.size() > capLines) {
            lines.erase(lines.begin(), lines.begin() + (lines.size() - capLines));
        }
        std::ofstream out(filepath);
        if (out.is_open()) {
            for (const auto& l : lines) {
                out << l << "\n";
            }
            out.close();
        }
    }

public:
    void Update() {
        uintptr_t world = PatternScanner::GetGWorldPtr();
        if (!world) return;

        // ── Kamera ────────────────────────────────────────────
        UpdateCamera(world);

        // ── Level → Actors ────────────────────────────────────
        uintptr_t level = SafeReadVal<uintptr_t>(world + ue4_offsets::PersistentLevel);
        if (!level) return;

        TArray<uintptr_t> actors;
        if (!SafeRead(level + ue4_offsets::Actors, &actors, sizeof(TArray<uintptr_t>))) return;
        if (!actors.IsValid() || actors.Num() > 100000) return;

        totalEntityCount = actors.Num();

        // ── Auto-lock (T3) ────────────────────────────────────
        if (lockedRootOff == 0) {
            const uintptr_t rootOffsets[] = { 0x130, 0x138, 0x140, 0x198, 0x190, 0x1A0, 0x128 };
            const uintptr_t ctwOffsets[] = { 0x1C0, 0x1D0, 0x1E0, 0x1F0, 0x220 };
            const uintptr_t relLocOffsets[] = { 0x11C, 0x128, 0x12C, 0x140 };

            bool locked = false;
            std::vector<uintptr_t> testActors;
            for (int i = 0; i < actors.Num() && testActors.size() < 32; i++) {
                uintptr_t actor = SafeReadVal<uintptr_t>((uintptr_t)actors.Data + i * sizeof(uintptr_t));
                if (actor >= 0x10000) {
                    testActors.push_back(actor);
                }
            }

            // Try CtW first
            for (uintptr_t rOff : rootOffsets) {
                for (uintptr_t cOff : ctwOffsets) {
                    int validCount = 0;
                    for (uintptr_t act : testActors) {
                        uintptr_t root = SafeReadVal<uintptr_t>(act + rOff);
                        if (!root) continue;
                        FVector t = SafeReadVal<FVector>(root + cOff + 0x10);
                        if (std::isnan(t.X) || std::isnan(t.Y) || std::isnan(t.Z)) continue;
                        if (std::isinf(t.X) || std::isinf(t.Y) || std::isinf(t.Z)) continue;
                        if (std::abs(t.X) > 1e8 || std::abs(t.Y) > 1e8 || std::abs(t.Z) > 1e8) continue;
                        if (t.X == 0.f && t.Y == 0.f && t.Z == 0.f) continue;
                        float d = t.DistTo(cameraLocation);
                        if (d > 0.1f && d < 100000.f) {
                            validCount++;
                        }
                    }
                    if (validCount >= 3) {
                        lockedRootOff = rOff;
                        lockedCtWOff = cOff;
                        posMode = 0;
                        locked = true;
                        printf("[GP] Auto-locked CtW Translation: RootComponent=0x%llX, CtW=0x%llX\n", rOff, cOff);
                        break;
                    }
                }
                if (locked) break;
            }

            // If CtW failed, try RelativeLocation fallback
            if (!locked) {
                for (uintptr_t rOff : rootOffsets) {
                    for (uintptr_t rlOff : relLocOffsets) {
                        int validCount = 0;
                        for (uintptr_t act : testActors) {
                            uintptr_t root = SafeReadVal<uintptr_t>(act + rOff);
                            if (!root) continue;
                            FVector t = SafeReadVal<FVector>(root + rlOff);
                            if (std::isnan(t.X) || std::isnan(t.Y) || std::isnan(t.Z)) continue;
                            if (std::isinf(t.X) || std::isinf(t.Y) || std::isinf(t.Z)) continue;
                            if (std::abs(t.X) > 1e8 || std::abs(t.Y) > 1e8 || std::abs(t.Z) > 1e8) continue;
                            if (t.X == 0.f && t.Y == 0.f && t.Z == 0.f) continue;
                            float d = t.DistTo(cameraLocation);
                            if (d > 0.1f && d < 100000.f) {
                                validCount++;
                            }
                        }
                        if (validCount >= 3) {
                            lockedRootOff = rOff;
                            lockedRelLocOff = rlOff;
                            posMode = 1;
                            locked = true;
                            printf("[GP] Auto-locked RelativeLocation: RootComponent=0x%llX, RelLoc=0x%llX\n", rOff, rlOff);
                            break;
                        }
                    }
                    if (locked) break;
                }
            }
        }

        // ── Local player bul ───────────────────────────────────
        localPlayerPtr = 0;
        localPlayerIsProximity = false;
        localTeamID = -1;
        isInGame = false;

        // GameInstance → LocalPlayers
        uintptr_t gameInst = SafeReadVal<uintptr_t>(world + ue4_offsets::GameInstance);
        if (gameInst) {
            TArray<uintptr_t> localPlayers;
            if (SafeRead(gameInst + 0x38, &localPlayers, sizeof(TArray<uintptr_t>)) && localPlayers.IsValid() && localPlayers.Num() > 0) {
                uintptr_t localPl = SafeReadVal<uintptr_t>((uintptr_t)localPlayers.Data);
                if (localPl) {
                    uintptr_t pc = SafeReadVal<uintptr_t>(localPl + 0x30);
                    if (pc) {
                        uintptr_t pawn = SafeReadVal<uintptr_t>(pc + ue4_offsets::AcknowledgedPawn);
                        if (pawn) {
                            localPlayerPtr = pawn;
                            uintptr_t ps = SafeReadVal<uintptr_t>(pawn + ue4_offsets::PlayerState);
                            if (ps) {
                                localTeamID = SafeReadVal<int32_t>(ps + ue4_offsets::TeamNumber, -1);
                                isInGame = true;
                            }
                        }
                    }
                }
            }
        }

        if (!localPlayerPtr) {
            localPlayerPtr = FindLocalByProximity(actors);
            localPlayerIsProximity = true;
        }

        // ── Oyun dışındayken entity tarama atla ──────────────────
        if (!isInGame) {
            std::unique_lock<std::shared_mutex> lock(playerMutex);
            players.clear();
            playerCount = 0;
            return;
        }

        // ── Entity'leri tara ──────────────────────────────────
        std::vector<EntityData> tempPlayers;
        tempPlayers.reserve(64);

        auto has = [](const std::string& s, const std::string& key) -> bool {
            if (key.empty()) return false;
            auto it = std::search(
                s.begin(), s.end(),
                key.begin(), key.end(),
                [](char ch1, char ch2) { return std::tolower(ch1) == std::tolower(ch2); }
            );
            return it != s.end();
        };

        for (int i = 0; i < actors.Num(); i++) {
            uintptr_t actor = SafeReadVal<uintptr_t>((uintptr_t)actors.Data + i * sizeof(uintptr_t));
            if (!actor || actor < 0x10000) continue;

            std::string className = GetClassName(actor);
            std::string instName  = GetObjectName(actor);

            // ── Item/Loot kategori tespiti (sıkı eşleştirme) ─────────────
            bool isPickup = has(className,"BP_Pickup") || has(instName,"BP_Pickup");
            bool isChest  = has(className,"LootChest") || has(instName,"LootChest");
            bool isAmmo   = has(className,"AmmoBox")   || has(instName,"AmmoBox");
            bool isWeaponPickup = has(className,"PickupWeapon") || has(instName,"PickupWeapon");
            bool isShip   = has(className,"BP_Ship") || has(instName,"BP_Ship");
            bool isItem   = isPickup || isChest || isAmmo || isWeaponPickup;

            // ── Karakter tespiti (PlayerState ZORUNLU) ────────────────────
            uintptr_t ps   = SafeReadVal<uintptr_t>(actor + ue4_offsets::PlayerState);
            uintptr_t root = SafeReadVal<uintptr_t>(actor + ue4_offsets::RootComponent);

            // CharacterMesh @ 0x0610 (ABP_Character_C), fallback 0x280
            uintptr_t mesh = SafeReadVal<uintptr_t>(actor + 0x0610);
            if (!mesh || mesh < 0x10000)
                mesh = SafeReadVal<uintptr_t>(actor + ue4_offsets::Mesh);

            // Gerçek oyuncu: PlayerState + mesh + root
            bool isRealPlayer = (ps != 0 && ps > 0x10000 && mesh != 0 && root != 0);

            // NPC (PlayerState olmadan): sınıf adında AI/NPC/Bot + mesh + root
            bool isRealNPC = (!ps && mesh != 0 && root != 0 &&
                              (has(className,"AI") || has(className,"NPC") || has(className,"Bot")));

            bool isCharacterEntity = isRealPlayer || isRealNPC;

            if (!isCharacterEntity && !isItem && !isShip) continue;

            // Read position using locked offsets (T3)
            FVector pos{};
            if (lockedRootOff != 0) {
                uintptr_t rootObj = SafeReadVal<uintptr_t>(actor + lockedRootOff);
                if (rootObj) {
                    if (posMode == 0) {
                        pos = SafeReadVal<FVector>(rootObj + lockedCtWOff + 0x10);
                    } else {
                        pos = SafeReadVal<FVector>(rootObj + lockedRelLocOff);
                    }
                }
            } else {
                pos = SafeReadVal<FVector>(root + ue4_offsets::RelativeLocation);
            }

            if (pos.IsZero() || std::isnan(pos.X) || std::isnan(pos.Y) || std::isnan(pos.Z)) continue;

            float dist = pos.DistTo(cameraLocation);
            if (dist > 100000.f || dist < 0.1f) continue;

            EntityData ent;
            ent.ptr      = actor;
            ent.position = pos;
            ent.distance = dist;
            ent.isLocal  = (actor == localPlayerPtr);

            // ── Kind sınıflandırması ─────────────────────────────────────
            if (isWeaponPickup)
                ent.kind = EntityKind::Weapon;
            else if (isChest)
                ent.kind = EntityKind::Chest;
            else if (isAmmo)
                ent.kind = EntityKind::Ammo;
            else if (isPickup)
                ent.kind = EntityKind::Item;
            else if (isShip)
                ent.kind = EntityKind::Ship;
            else if (isCharacterEntity)
                ent.kind = isRealNPC ? EntityKind::NPC : EntityKind::Player;

            // isAlive / Health soft-fail (T6)
            ent.isAlive = (mesh != 0); // default true when mesh is valid
            bool dead1 = SafeReadVal<bool>(actor + 0x8F6, false);
            bool dead2 = SafeReadVal<bool>(actor + 0x758, false);
            bool dead3 = SafeReadVal<bool>(actor + 0x57C, false);
            if (dead1 || dead2 || dead3) {
                ent.isAlive = false;
            }

            // Health multi-offset
            int32_t hpVal = 0;
            int32_t maxHpVal = 0;
            const uintptr_t hpOffsets[] = { 0x760, 0x6C8, 0x778 };
            const uintptr_t maxHpOffsets[] = { 0x764, 0x6CC, 0x780 };
            for (size_t idx = 0; idx < 3; idx++) {
                int32_t hp = SafeReadVal<int32_t>(actor + hpOffsets[idx], -1);
                int32_t maxHp = SafeReadVal<int32_t>(actor + maxHpOffsets[idx], -1);
                if (hp > 0 && hp <= 10000 && maxHp > 0 && maxHp <= 10000) {
                    hpVal = hp;
                    maxHpVal = maxHp;
                    break;
                }
            }
            if (hpVal <= 0) {
                hpVal = SafeReadVal<int32_t>(actor + ue4_offsets::Health, 100);
                maxHpVal = SafeReadVal<int32_t>(actor + ue4_offsets::MaxHealth, 100);
            }
            if (maxHpVal <= 0) maxHpVal = 100;
            if (hpVal < 0) hpVal = 0;
            if (hpVal > maxHpVal) hpVal = maxHpVal;

            ent.health    = (float)hpVal;
            ent.maxHealth = (float)maxHpVal;

            // PlayerState → isim + takım
            if (ps) {
                FString fname;
                if (SafeRead(ps + ue4_offsets::PlayerNamePrivate, &fname, sizeof(FString))) {
                    if (fname.Data && fname.Count > 0 && fname.Count < 64) {
                        wchar_t wbuf[64] = {0};
                        if (SafeRead((uintptr_t)fname.Data, wbuf, fname.Count * sizeof(wchar_t))) {
                            ent.wname = std::wstring(wbuf, fname.Count);
                            ent.name  = WcharToUtf8(ent.wname);
                        }
                    }
                }
                ent.teamID = SafeReadVal<int32_t>(ps + ue4_offsets::TeamNumber, -1);
            }

            if (ent.name.empty()) {
                ent.name = instName.empty() ? className : instName;
                ent.wname = std::wstring(ent.name.begin(), ent.name.end());
            }

            ent.isNPC  = (ent.kind == EntityKind::Player) &&
                         (!ps || has(className, "AI")
                               || has(className, "NPC")
                               || has(className, "Bot")
                               || has(instName, "AI")
                               || has(instName, "NPC")
                               || has(instName, "Bot"));
            if (ent.isNPC) ent.kind = EntityKind::NPC;

            ent.isEnemy = !ent.isLocal && (localTeamID == -1 || ent.teamID != localTeamID);

            // ── Item/Pickup özel veri okuma ──────────────────────────────
            if (isItem || isChest) {
                // itemAmount — ABP_PickupBase_C::Amount_ @ 0x0348
                ent.itemAmount = SafeReadVal<int32_t>(actor + 0x0348, 0);
                // Chest tip adı — CurrentChestType @ 0x0248 (ABP_LootChest_C)
                if (isChest) {
                    int32_t chestType = SafeReadVal<int32_t>(actor + 0x0248, 0);
                    if (chestType == 0) ent.itemType = "Small Chest";
                    else if (chestType == 1) ent.itemType = "Medium Chest";
                    else if (chestType == 2) ent.itemType = "Large Chest";
                    else ent.itemType = "Chest";
                } else {
                    ent.itemType = instName.empty() ? className : instName;
                }
                // Item'ların isim alanını doldur
                if (ent.name.empty()) {
                    ent.name = isChest ? ent.itemType :
                               isAmmo  ? "Ammo Box" :
                               isWeaponPickup ? "Weapon" : "Item";
                    if (!ent.name.empty())
                        ent.wname = std::wstring(ent.name.begin(), ent.name.end());
                }
                ent.isAlive = true; // item'lar "alive"
                ent.isVisible = true;
                tempPlayers.push_back(ent);
                continue; // karakter bloklarını atla
            }

            // ── Karakter visibility ──────────────────────────────────────
            if (mesh) {
                uint8_t bitfield = SafeReadVal<uint8_t>(mesh + 0x0607);
                ent.isVisible = (bitfield & 0x40) != 0;
            } else {
                ent.isVisible = true;
            }

            // Bone reading
            ReadBonePositions(actor, ent);

            if (ent.boneHead.IsZero()) {
                ent.headPos = ent.position + FVector(0, 0, 90.f);
                ent.feetPos = ent.position;
            } else {
                ent.headPos = ent.boneHead;
                ent.feetPos = ent.bonePelvis.IsZero() ? ent.position : ent.bonePelvis;
            }

            tempPlayers.push_back(ent);
        }

        // T2 Diagnostics Output logic
        static int frameCounter = 0;
        frameCounter++;
        if (frameCounter >= 60) {
            frameCounter = 0;
            std::string diagLine = "Accepted: " + std::to_string(tempPlayers.size());
            int limit = (std::min)((int)tempPlayers.size(), 5);
            for (int k = 0; k < limit; k++) {
                diagLine += " | " + GetClassName(tempPlayers[k].ptr);
            }
            LogDiagLine("C:\\Users\\Lyrex\\Desktop\\22222\\scratch\\diag.txt", diagLine, 200);

            // If zero accepted but Actors count is high
            if (tempPlayers.empty() && totalEntityCount > 0) {
                std::string actorNames = "ActorsCount: " + std::to_string(totalEntityCount);
                int limitActors = (std::min)(totalEntityCount, 30);
                for (int k = 0; k < limitActors; k++) {
                    uintptr_t actor = SafeReadVal<uintptr_t>((uintptr_t)actors.Data + k * sizeof(uintptr_t));
                    if (actor >= 0x10000) {
                        actorNames += "\n" + GetClassName(actor) + " (" + GetObjectName(actor) + ")";
                    }
                }
                std::ofstream actorsOut("C:\\Users\\Lyrex\\Desktop\\22222\\scratch\\actors.txt");
                if (actorsOut.is_open()) {
                    actorsOut << actorNames;
                    actorsOut.close();
                }
            }
        }

        {
            std::unique_lock<std::shared_mutex> lock(playerMutex);
            players = std::move(tempPlayers);
            playerCount = (int)players.size();
        }
    }

    // mesh: dışarıdan çözülmüş skeletal mesh component pointer'ı (0x0610 ya da 0x280)
    void ReadBonePositions(uintptr_t actor, EntityData& ent, uintptr_t mesh = 0) {
        ent.boneHead   = {};
        ent.boneChest  = {};
        ent.bonePelvis = {};

        // Eğer dışarıdan geçilmediyse, önce 0x0610 (CharacterMesh), sonra 0x280 dene
        if (!mesh || mesh < 0x10000) {
            mesh = SafeReadVal<uintptr_t>(actor + 0x0610);
            if (!mesh || mesh < 0x10000)
                mesh = SafeReadVal<uintptr_t>(actor + ue4_offsets::Mesh);
        }
        if (!mesh || mesh < 0x10000) return;

        // CachedComponentSpaceTransforms @ 0x0750 (confirmed for UE 4.27)
        const uintptr_t boneArrayOff = 0x0750;
        TArray<FTransform> boneTransforms;
        if (!SafeRead(mesh + boneArrayOff, &boneTransforms, sizeof(TArray<FTransform>))) return;
        if (!boneTransforms.IsValid() || boneTransforms.Num() <= 0) {
            // Fallback: SDK offset
            if (!SafeRead(mesh + ue4_offsets::CachedComponentSpaceTransforms, &boneTransforms, sizeof(TArray<FTransform>))) return;
            if (!boneTransforms.IsValid()) return;
        }

        // ComponentToWorld — 0x01C0 veya lockedCtWOff
        FTransform c2w{};
        const uintptr_t c2wCandidates[] = { 0x01C0, 0x01D0, 0x01E0, 0x0220, ue4_offsets::ComponentToWorld };
        for (uintptr_t cOff : c2wCandidates) {
            FTransform candidate = SafeReadVal<FTransform>(mesh + cOff);
            // Geçerli bir scale ve translation kontrolü
            float sx = candidate.Scale3D.X, sy = candidate.Scale3D.Y, sz = candidate.Scale3D.Z;
            if (sx > 0.01f && sx < 100.f && sy > 0.01f && sy < 100.f && sz > 0.01f && sz < 100.f
                && !std::isnan(candidate.Translation.X) && std::abs(candidate.Translation.X) < 1e7f) {
                c2w = candidate;
                break;
            }
        }

        auto getBoneWorld = [&](int idx) -> FVector {
            if (idx < 0 || idx >= boneTransforms.Num()) return {};
            FTransform t;
            if (SafeRead((uintptr_t)boneTransforms.Data + idx * sizeof(FTransform), &t, sizeof(FTransform))) {
                return TransformVector(c2w, t.Translation);
            }
            return {};
        };

        int boneCount = boneTransforms.Num();
        if (boneCount > 5) {
            // Bone index'leri: 8=baş, 6=boyun, 5=göğüs, 3=pelvis, 1=kök
            // Eğer boneCount yeterliyse ideal index'leri kullan
            int headIdx   = (boneCount > 8)  ? 8 : boneCount - 1;
            int chestIdx  = (boneCount > 5)  ? 5 : boneCount / 2;
            int pelvisIdx = (boneCount > 3)  ? 3 : 1;
            ent.boneHead   = getBoneWorld(headIdx);
            ent.boneChest  = getBoneWorld(chestIdx);
            ent.bonePelvis = getBoneWorld(pelvisIdx);

            // Sıfır çıkarsa daha küçük index'leri dene
            if (ent.boneHead.IsZero() && boneCount > 6)
                ent.boneHead = getBoneWorld(6);
            if (ent.bonePelvis.IsZero() && boneCount > 1)
                ent.bonePelvis = getBoneWorld(1);
        }
    }

    // ── Kamera ──────────────────────────────────────────────────────
    void UpdateCamera(uintptr_t world) {
        w2sPassCount = 0; // Reset counter for new frame

        uintptr_t gameInst = SafeReadVal<uintptr_t>(world + ue4_offsets::GameInstance);
        if (!gameInst) return;

        TArray<uintptr_t> localPlayers;
        if (!SafeRead(gameInst + 0x38, &localPlayers, sizeof(TArray<uintptr_t>))) return;
        if (!localPlayers.IsValid() || localPlayers.Num() == 0) return;

        uintptr_t localPl = SafeReadVal<uintptr_t>((uintptr_t)localPlayers.Data);
        if (!localPl) return;

        uintptr_t pc = SafeReadVal<uintptr_t>(localPl + 0x30);
        if (!pc) return;

        uintptr_t camMgr = SafeReadVal<uintptr_t>(pc + ue4_offsets::PlayerCameraManager);
        if (!camMgr) return;

        // FCameraCacheEntry layout detection (T4)
        if (lockedCameraCacheOff == 0) {
            const uintptr_t cacheOffsets[] = { 0x1AE0, 0x1AF0, 0x1B00, 0x22B0 };
            for (uintptr_t cOff : cacheOffsets) {
                uintptr_t cache = camMgr + cOff;
                FVector loc = SafeReadVal<FVector>(cache + 0x10);
                float fov = SafeReadVal<float>(cache + 0x28);
                if (fov >= 40.f && fov <= 120.f && !loc.IsZero()) {
                    lockedCameraCacheOff = cOff;
                    lockedCameraPOVOff = 0x10;
                    printf("[GP] Locked Camera Cache Layout: Offset=0x%llX, POV=0x10, FOV=%.1f\n", cOff, fov);
                    break;
                }
            }
            if (lockedCameraCacheOff == 0) {
                lockedCameraCacheOff = 0x1AE0;
                lockedCameraPOVOff = 0x10;
            }
        }

        uintptr_t cache = camMgr + lockedCameraCacheOff;
        cameraLocation = SafeReadVal<FVector>(cache + lockedCameraPOVOff);
        cameraRotation = SafeReadVal<FRotator>(cache + lockedCameraPOVOff + 0x0C);
        cameraFOV      = SafeReadVal<float>(cache + lockedCameraPOVOff + 0x18);

        // View-projection matrix oluştur
        BuildViewProjection();
    }

    bool ProjectWorldToScreen(const FVector& world, FVector2D& out, int sw, int sh) const {
        FVector delta = world - cameraLocation;
        float pitch = DegToRad(cameraRotation.Pitch);
        float yaw   = DegToRad(cameraRotation.Yaw);
        FVector forward{ cosf(pitch)*cosf(yaw), cosf(pitch)*sinf(yaw), sinf(pitch) };
        FVector right{ -sinf(yaw), cosf(yaw), 0.f };
        FVector up{
            right.Y*forward.Z - right.Z*forward.Y,
            right.Z*forward.X - right.X*forward.Z,
            right.X*forward.Y - right.Y*forward.X
        };
        float x = delta.Dot(right);
        float y = delta.Dot(up);
        float z = delta.Dot(forward);
        if (z < 1.f) return false;
        float tanHalf = tanf(DegToRad(cameraFOV) * 0.5f);
        if (tanHalf < 1e-4f) return false;
        float aspect = (float)sw / (float)sh;
        out.X = (sw * 0.5f) + (x / (z * tanHalf * aspect)) * (sw * 0.5f);
        out.Y = (sh * 0.5f) - (y / (z * tanHalf)) * (sh * 0.5f);
        bool visible = out.X > -200 && out.X < sw + 200 &&
                       out.Y > -200 && out.Y < sh + 200;
        if (visible) {
            w2sPassCount++;
        }
        return visible;
    }

    // ── View-Projection Matrix ─────────────────────────────────────
    void BuildViewProjection() {
        FVector loc = cameraLocation;
        FRotator rot = cameraRotation;

        float pitch = DegToRad(rot.Pitch);
        float yaw   = DegToRad(rot.Yaw);
        float roll  = DegToRad(rot.Roll);

        float sP = sinf(pitch), cP = cosf(pitch);
        float sY = sinf(yaw),   cY = cosf(yaw);
        float sR = sinf(roll),  cR = cosf(roll);

        FVector vAxisX = { cP * cY, cP * sY, sP };
        FVector vAxisY = { sR * sP * cY - cR * sY, sR * sP * sY + cR * cY, -sR * cP };
        FVector vAxisZ = { cR * sP * cY + sR * sY, cR * sP * sY - sR * cY, -cR * cP };

        FMatrix view;
        view.M[0][0] = vAxisX.X; view.M[0][1] = vAxisY.X; view.M[0][2] = vAxisZ.X; view.M[0][3] = 0;
        view.M[1][0] = vAxisX.Y; view.M[1][1] = vAxisY.Y; view.M[1][2] = vAxisZ.Y; view.M[1][3] = 0;
        view.M[2][0] = vAxisX.Z; view.M[2][1] = vAxisY.Z; view.M[2][2] = vAxisZ.Z; view.M[2][3] = 0;
        view.M[3][0] = -loc.Dot(vAxisX); view.M[3][1] = -loc.Dot(vAxisY); view.M[3][2] = -loc.Dot(vAxisZ); view.M[3][3] = 1;

        // Projection Matrix (RH perspective)
        float fovRad = DegToRad(cameraFOV);
        float aspect = 16.f / 9.f; // Fallback or screen aspect
        float scale = 1.f / tanf(fovRad / 2.f);

        FMatrix proj;
        memset(&proj, 0, sizeof(proj));
        proj.M[0][0] = scale / aspect;
        proj.M[1][1] = scale;
        proj.M[2][2] = 0.f;
        proj.M[2][3] = 1;
        proj.M[3][2] = 1;
        proj.M[3][3] = 0;

        // Multiply: proj * view
        FMatrix result;
        memset(&result, 0, sizeof(result));
        for (int r = 0; r < 4; r++)
            for (int c = 0; c < 4; c++)
                for (int k = 0; k < 4; k++)
                    result.M[r][c] += proj.M[r][k] * view.M[k][c];

        viewProjectionMatrix = result;
    }

    // ── Proximity-based local player bul ─────────────────────────────
    uintptr_t FindLocalByProximity(const TArray<uintptr_t>& actors) {
        float bestDist = 5.f; // 5cm = aynı pozisyon
        uintptr_t best = 0;

        for (int i = 0; i < actors.Num(); i++) {
            uintptr_t actor = SafeReadVal<uintptr_t>((uintptr_t)actors.Data + i * sizeof(uintptr_t));
            if (!actor) continue;
            uintptr_t rc = SafeReadVal<uintptr_t>(actor + ue4_offsets::RootComponent);
            if (!rc) continue;
            FVector pos = SafeReadVal<FVector>(rc + ue4_offsets::RelativeLocation);
            float d = pos.DistTo(cameraLocation);
            if (d < bestDist) { bestDist = d; best = actor; }
        }
        return best;
    }

    // ── Thread-safe accessors ──────────────────────────────────────
    std::vector<EntityData> GetPlayers() const {
        std::shared_lock<std::shared_mutex> lock(playerMutex);
        return players;
    }
};
