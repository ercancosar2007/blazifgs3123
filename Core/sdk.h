#pragma once
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <string>
#include <vector>
#include <xmmintrin.h>
#include <emmintrin.h>

// ═══════════════════════════════════════════════════════════════════════
// FVector (12 bytes) — UE4 3D vektör, float
// ═══════════════════════════════════════════════════════════════════════
struct FVector {
    float X, Y, Z;
    FVector() : X(0), Y(0), Z(0) {}
    FVector(float x, float y, float z) : X(x), Y(y), Z(z) {}
    FVector operator-(const FVector& o) const { return { X - o.X, Y - o.Y, Z - o.Z }; }
    FVector operator+(const FVector& o) const { return { X + o.X, Y + o.Y, Z + o.Z }; }
    FVector operator*(float s) const { return { X * s, Y * s, Z * s }; }
    float Size() const { return sqrtf(X*X + Y*Y + Z*Z); }
    float Dot(const FVector& o) const { return X*o.X + Y*o.Y + Z*o.Z; }
    float DistTo(const FVector& o) const { return (*this - o).Size(); }
    bool IsZero() const { return X == 0 && Y == 0 && Z == 0; }
    FVector Normalized() const {
        float len = Size();
        if (len < 0.0001f) return {0,0,0};
        return { X/len, Y/len, Z/len };
    }
};

// ═══════════════════════════════════════════════════════════════════════
// FVector2D (8 bytes)
// ═══════════════════════════════════════════════════════════════════════
struct FVector2D {
    float X, Y;
    FVector2D() : X(0), Y(0) {}
    FVector2D(float x, float y) : X(x), Y(y) {}
};

// ═══════════════════════════════════════════════════════════════════════
// FRotator (12 bytes) — Pitch, Yaw, Roll
// ═══════════════════════════════════════════════════════════════════════
struct FRotator {
    float Pitch, Yaw, Roll;
    FRotator() : Pitch(0), Yaw(0), Roll(0) {}
    FRotator(float p, float y, float r) : Pitch(p), Yaw(y), Roll(r) {}
};

// ═══════════════════════════════════════════════════════════════════════
// FQuat (16 bytes) — Kuaterniyon dönüş
// ═══════════════════════════════════════════════════════════════════════
struct FQuat {
    float X, Y, Z, W;
};

// ═══════════════════════════════════════════════════════════════════════
// FTransform — UE4.27 kırılımı (4x FVector = 48 bytes)
// Rotation (FQuat) + Translation (FVector) + Scale3D (FVector)
// ═══════════════════════════════════════════════════════════════════════
struct FTransform {
    FQuat   Rotation;     // 0x00
    FVector Translation;  // 0x10
    float   pad1;         // 0x1C
    FVector Scale3D;      // 0x20
    float   pad2;         // 0x2C
};
static_assert(sizeof(FTransform) == 0x30, "FTransform");

// ═══════════════════════════════════════════════════════════════════════
// FMatrix (64 bytes) — 4x4 column-major
// ═══════════════════════════════════════════════════════════════════════
struct FMatrix {
    float M[4][4];

    FMatrix() { memset(M, 0, sizeof(M)); M[0][0]=M[1][1]=M[2][2]=M[3][3]=1.f; }

    // WorldToScreen — perspektif projeksiyon
    bool WorldToScreen(const FVector& worldPos, FVector2D& screenPos, int sw, int sh) const {
        float w = M[3][0]*worldPos.X + M[3][1]*worldPos.Y + M[3][2]*worldPos.Z + M[3][3];
        if (w < 0.01f) return false;
        float x = (M[0][0]*worldPos.X + M[0][1]*worldPos.Y + M[0][2]*worldPos.Z + M[0][3]) / w;
        float y = (M[1][0]*worldPos.X + M[1][1]*worldPos.Y + M[1][2]*worldPos.Z + M[1][3]) / w;
        screenPos.X = (sw / 2.f) * (1.f + x);
        screenPos.Y = (sh / 2.f) * (1.f - y);
        return true;
    }
};

// ═══════════════════════════════════════════════════════════════════════
// FName (4 bytes) — UE4.23+ ComparisonIndex
// ═══════════════════════════════════════════════════════════════════════
typedef uint32_t FName;

// ═══════════════════════════════════════════════════════════════════════
// FString (16 bytes) — UE4 dinamik string (TArray<TCHAR>)
// ═══════════════════════════════════════════════════════════════════════
struct FString {
    wchar_t* Data;      // 0x00
    int32_t  Count;     // 0x08
    int32_t  Max;       // 0x0C
};

// ═══════════════════════════════════════════════════════════════════════
// TArray<T> — UE4 dinamik dizi (16 bytes)
// ═══════════════════════════════════════════════════════════════════════
template<typename T>
struct TArray {
    T*      Data;       // 0x00
    int32_t Count;      // 0x08
    int32_t Max;        // 0x0C

    T operator[](int i) const { return Data[i]; }
    int32_t Num() const { return Count; }
    bool IsValid() const { return Data != nullptr && Count > 0 && Count < 100000; }
};

// ═══════════════════════════════════════════════════════════════════════
// UE4 offset sabitleri (Blazing Sails 4.27.2 x64)
// ============================================================================
namespace ue4_offsets {
    // UObject base
    inline constexpr uintptr_t VTable          = 0x00;
    inline constexpr uintptr_t ObjectFlags     = 0x08;
    inline constexpr uintptr_t InternalIndex   = 0x0C;
    inline constexpr uintptr_t ClassPrivate    = 0x10;  // UClass*
    inline constexpr uintptr_t NamePrivate     = 0x18;  // FName
    inline constexpr uintptr_t OuterPrivate    = 0x20;  // UObject*

    // UWorld
    inline constexpr uintptr_t PersistentLevel = 0x30;  // ULevel*
    inline constexpr uintptr_t NetDriver       = 0x38;
    inline constexpr uintptr_t GameState       = 0x120;
    inline constexpr uintptr_t GameInstance    = 0x180;
    inline constexpr uintptr_t AuthorityGameMode = 0x118;

    // ULevel
    inline constexpr uintptr_t Actors          = 0x98;  // TArray<AActor*>
    inline constexpr uintptr_t OwningWorld     = 0x00B8;

    // AActor
    inline constexpr uintptr_t RootComponent   = 0x0130;
    inline constexpr uintptr_t bHidden         = 0x0130 + 0x68;

    // ACharacter / APawn
    inline constexpr uintptr_t Mesh            = 0x0280; // USkeletalMeshComponent*
    inline constexpr uintptr_t PlayerState     = 0x0240;
    inline constexpr uintptr_t Controller      = 0x0258;
    inline constexpr uintptr_t CharacterMovement = 0x0288;

    // APlayerState
    inline constexpr uintptr_t PlayerNamePrivate = 0x0300;
    inline constexpr uintptr_t TeamNumber        = 0x0474;

    // APlayerController
    inline constexpr uintptr_t AcknowledgedPawn      = 0x02A0;
    inline constexpr uintptr_t PlayerCameraManager   = 0x02B8;
    inline constexpr uintptr_t ControlRotation       = 0x0288; // FRotator

    // APlayerCameraManager
    inline constexpr uintptr_t CameraCachePrivate  = 0x1AE0;

    // USceneComponent
    inline constexpr uintptr_t RelativeLocation    = 0x011C; // FVector
    inline constexpr uintptr_t RelativeRotation    = 0x0128;
    inline constexpr uintptr_t RelativeScale3D     = 0x0134;
    inline constexpr uintptr_t ComponentToWorld    = 0x01D0; // FTransform

    // USkeletalMeshComponent
    inline constexpr uintptr_t CachedBoneSpaceTransforms  = 0x0740;
    inline constexpr uintptr_t CachedComponentSpaceTransforms = 0x0750;
    inline constexpr uintptr_t ComponentSpaceTransformsArray = 0x0750;

    // UCharacterMovementComponent
    inline constexpr uintptr_t MaxWalkSpeed     = 0x018C; // float
    inline constexpr uintptr_t MaxFlySpeed      = 0x0198;
    inline constexpr uintptr_t GravityScale     = 0x0150;
    inline constexpr uintptr_t MovementMode     = 0x0168;

    // AUCharacter (Blazing Sails base character class — ABP_Character_C)
    inline constexpr uintptr_t Health           = 0x0760; // int32
    inline constexpr uintptr_t MaxHealth        = 0x0764; // int32
    inline constexpr uintptr_t CurrentWeapon    = 0x0000; // Unused, we use GetCurrentWeapon helper
    inline constexpr uintptr_t Inventory        = 0x0600;
    inline constexpr uintptr_t Gold             = 0x0000; // Unused
    inline constexpr uintptr_t bIsDead          = 0x08F6; // IsDead bool
    inline constexpr uintptr_t Spread           = 0x077C; // Character spread

    // AWeapon (Blazing Sails — ABP_WeaponBase_C)
    inline constexpr uintptr_t Ammo             = 0x0328; // ClipAmount
    inline constexpr uintptr_t AmmoReserve      = 0x032C; // ServerClipAmount
    inline constexpr uintptr_t RecoilX          = 0x0000; // Unused
    inline constexpr uintptr_t RecoilY          = 0x0000; // Unused
    inline constexpr uintptr_t FireRate         = 0x0380;

    // FNamePool yapisi (UE4.23+)
    // FNamePool +0x00: Lock (8)
    // FNamePool +0x08: CurrentBlock
    // FNamePool +0x0C: CurrentByteCursor
    // FNamePool +0x10: Blocks[8192] (uintptr_t array)
    // Her FNameEntry: 2-byte header + char[]
    //   Header layout: [len:6 bits][...]
    //   Actual string at entry+2, length = header >> 6
}

// ═══════════════════════════════════════════════════════════════════════
// Yardımcı fonksiyonlar
// ═══════════════════════════════════════════════════════════════════════
template<typename T>
inline T SafeReadLocal(uintptr_t addr, T fallback = T()) {
    if (addr < 0x10000 || addr > 0x7FFFFFFFFFFFULL) return fallback;
    T val = fallback;
    SIZE_T read = 0;
    ReadProcessMemory(GetCurrentProcess(), (LPCVOID)addr, &val, sizeof(T), &read);
    return val;
}

inline uintptr_t GetCurrentWeapon(uintptr_t localChar) {
    if (!localChar) return 0;
    
    // MainWeaponRefAll (0x0690)
    uintptr_t mainWep = SafeReadLocal<uintptr_t>(localChar + 0x0690);
    if (mainWep && !SafeReadLocal<bool>(mainWep + 0x030D)) { // Holstered at 0x030D
        return mainWep;
    }
    
    // SideArmRefAll (0x06A0)
    uintptr_t sideWep = SafeReadLocal<uintptr_t>(localChar + 0x06A0);
    if (sideWep && !SafeReadLocal<bool>(sideWep + 0x030D)) {
        return sideWep;
    }
    
    // MeleeRefAll (0x06B0)
    uintptr_t meleeWep = SafeReadLocal<uintptr_t>(localChar + 0x06B0);
    if (meleeWep && !SafeReadLocal<bool>(meleeWep + 0x030D)) {
        return meleeWep;
    }
    
    return 0;
}

inline std::string WcharToUtf8(const std::wstring& ws) {
    if (ws.empty()) return {};
    int sz = WideCharToMultiByte(CP_UTF8, 0, ws.data(), (int)ws.size(), nullptr, 0, nullptr, nullptr);
    std::string out(sz, '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws.data(), (int)ws.size(), out.data(), sz, nullptr, nullptr);
    return out;
}

inline std::wstring Utf8ToWchar(const std::string& s) {
    if (s.empty()) return {};
    int sz = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring out(sz, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), out.data(), sz);
    return out;
}

inline float DegToRad(float deg) { return deg * 3.14159265358979323846f / 180.f; }
inline float RadToDeg(float rad) { return rad * 180.f / 3.14159265358979323846f; }
