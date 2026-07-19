#pragma once

// Blazing Sails UE4 Manny skeleton bone map
// BU DEĞERLER OYUN DUMP'INDAN GÜNCELLENMELİ!
// Geçici: UE4 Manny/Quinn skeleton (ortak)

enum class EBone : int {
    Root         = 0,
    Pelvis       = 1,
    Spine_01     = 2,
    Spine_02     = 3,
    Spine_03     = 4,
    Spine_04     = 5,
    Spine_05     = 6,
    Neck_01      = 7,
    Head         = 8,

    Clavicle_L   = 62,
    UpperArm_L   = 63,
    ForeArm_L    = 65,
    Hand_L       = 67,

    Clavicle_R   = 38,
    UpperArm_R   = 39,
    ForeArm_R    = 41,
    Hand_R       = 43,

    Thigh_L      = 74,
    Calf_L       = 76,
    Foot_L       = 78,

    Thigh_R      = 82,
    Calf_R       = 84,
    Foot_R       = 86,
};

// ESP skeleton bağlantıları
inline const std::pair<int, int> skeletonConnections[] = {
    {0, 1},   // Root → Pelvis
    {1, 2}, {2, 3}, {3, 4}, {4, 5}, {5, 6}, // Spine
    {6, 7}, {7, 8},  // Neck → Head

    // Sol kol
    {6, 62}, {62, 63}, {63, 65}, {65, 67},
    // Sağ kol
    {6, 38}, {38, 39}, {39, 41}, {41, 43},

    // Sol bacak
    {1, 74}, {74, 76}, {76, 78},
    // Sağ bacak
    {1, 82}, {82, 84}, {84, 86},
};
inline constexpr int skeletonConnectionCount =
    sizeof(skeletonConnections) / sizeof(skeletonConnections[0]);
