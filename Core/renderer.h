#pragma once
#include <cstdint>
#include <cmath>
#include <vector>
#include "imgui.h"
#include "sdk.h"

// ImGui draw list ile çizim yapan wrapper
// NOT: ImGui::GetForegroundDrawList() bu header dahil edilmeden ÖNCE 
// imgui.h include edilmiş olmalı. Bu header sadece yardımcı fonksiyonları tanımlar.

namespace Renderer {
    // ── Renkler (ABGR) ──────────────────────────────────────────────
    inline constexpr uint32_t White   = 0xFFFFFFFF;
    inline constexpr uint32_t Black   = 0xFF000000;
    inline constexpr uint32_t Red     = 0xFF0000FF;
    inline constexpr uint32_t Green   = 0xFF00FF00;
    inline constexpr uint32_t Blue    = 0xFFFF0000;
    inline constexpr uint32_t Yellow  = 0xFF00FFFF;
    inline constexpr uint32_t Cyan    = 0xFFFFFF00;
    inline constexpr uint32_t Orange  = 0xFF0099FF;
    inline constexpr uint32_t Purple  = 0xFFFF00FF;
    inline constexpr uint32_t Gray    = 0xFF888888;
    inline constexpr uint32_t DarkGray= 0xFF333333;

    // Health → gradient renk (yeşil → sarı → kırmızı)
    inline uint32_t HealthColor(float ratio) {
        ratio = std::clamp(ratio, 0.f, 1.f);
        uint8_t r = (uint8_t)((1.f - ratio) * 255.f);
        uint8_t g = (uint8_t)(ratio * 255.f);
        return (0xFFu << 24) | (g << 8) | r;
    }

    // ── çizim fonksiyonları (ImDrawList* dl parametresiyle) ─────────
    // Bunlar menu.h veya esp.h içinden çağrılır.
    // ImDrawList* dl = ImGui::GetForegroundDrawList();

    inline void DrawBox(ImDrawList* dl, float x, float y, float w, float h,
                        uint32_t color, float thickness = 1.5f) {
        dl->AddRect({x, y}, {x + w, y + h}, color, 0.f, 0, thickness);
    }

    inline void DrawCornerBox(ImDrawList* dl, float x, float y, float w, float h,
                              uint32_t color, float thickness = 1.5f) {
        float off = w * 0.25f;
        dl->AddLine({x, y}, {x + off, y}, color, thickness);
        dl->AddLine({x, y}, {x, y + off}, color, thickness);
        dl->AddLine({x + w, y}, {x + w - off, y}, color, thickness);
        dl->AddLine({x + w, y}, {x + w, y + off}, color, thickness);
        dl->AddLine({x, y + h}, {x + off, y + h}, color, thickness);
        dl->AddLine({x, y + h}, {x, y + h - off}, color, thickness);
        dl->AddLine({x + w, y + h}, {x + w - off, y + h}, color, thickness);
        dl->AddLine({x + w, y + h}, {x + w, y + h - off}, color, thickness);
    }

    inline void DrawFilledRect(ImDrawList* dl, float x, float y, float w, float h,
                               uint32_t color) {
        dl->AddRectFilled({x, y}, {x + w, y + h}, color);
    }

    inline void DrawLine(ImDrawList* dl, float x1, float y1, float x2, float y2,
                         uint32_t color, float thickness = 1.f) {
        dl->AddLine({x1, y1}, {x2, y2}, color, thickness);
    }

    inline void DrawCircle(ImDrawList* dl, float x, float y, float radius,
                           uint32_t color, float thickness = 1.f) {
        dl->AddCircle({x, y}, radius, color, 0, thickness);
    }

    inline void DrawText(ImDrawList* dl, float x, float y, uint32_t color,
                         const char* text) {
        dl->AddText({x, y}, color, text);
    }

    inline void DrawTextShadow(ImDrawList* dl, float x, float y, uint32_t color,
                               const char* text) {
        dl->AddText({x + 1, y + 1}, Black, text);
        dl->AddText({x, y}, color, text);
    }

    inline void DrawHealthBar(ImDrawList* dl, float x, float y, float h,
                              float ratio, float width = 4.f) {
        float barX = x - width - 2;
        float filledH = h * std::clamp(ratio, 0.f, 1.f);
        uint32_t col = HealthColor(ratio);
        dl->AddRectFilled({barX - 1, y - 1}, {barX + width + 1, y + h + 1}, DarkGray);
        dl->AddRectFilled({barX, y + (h - filledH)}, {barX + width, y + h}, col);
    }
}
