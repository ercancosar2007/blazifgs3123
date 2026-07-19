#pragma once
#include <cstdint>

// BU DEĞERLER DUMPER-7 ÇIKTISINDAN ALINIP YAZILACAK.
// Dumpspace'te Blazing Sails dump'ı var (hash: b82176c5).
// Oyunun Shipping exe'sinden dumper çalıştırıp şu offset'leri al:

namespace offsets {
    // ── Core engine globals (runtime pattern scan ile bulunur) ─────
    // scanner.h bunları otomatik bulur. Bulamazsa buradaki fallback'leri kullanır.
    inline uintptr_t GWorld   = 0x051A4738;  // pattern scan ile doldurulacak
    inline uintptr_t GNames   = 0x05022C80;  // FNamePool adresi
    inline uintptr_t GObjects = 0x0505F300;  // FUObjectArray adresi
    inline uint32_t  ProcessEventIndex = 68; // UObject::ProcessEvent vtable index

    inline bool GWorldScanSuccess = false;
    inline bool GNamesScanSuccess = false;
    inline bool GObjectsScanSuccess = false;

    // ── Blazing Sails specifik sınıf isimleri (FNamePool ile karşılaştırmak için) ──
    // Bunları dump'tan al: BP_PirateCharacter_C, BP_Ship_C, BP_Cannon_C vs.
    inline const char* PlayerCharacterClass = "BP_PirateCharacter_C";
    inline const char* AIClass              = "BP_AIPirate_C";
    inline const char* ShipClass            = "BP_Ship_C";
    inline const char* CannonClass          = "BP_Cannon_C";
    inline const char* TreasureClass        = "BP_Treasure_C";
}
