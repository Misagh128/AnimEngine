#pragma once
#include <imgui.h>
#include <string>

// ─── UIHelpers ────────────────────────────────────────────────────────────────
// accent: #D97757

namespace UIHelpers {

// ── Checkbox style ────────────────────────────────────────────────────────────
inline void pushCheckboxStyle() {
    ImGui::PushStyleColor(ImGuiCol_FrameBg,        ImVec4(0.180f, 0.180f, 0.176f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.220f, 0.220f, 0.216f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive,  ImVec4(0.220f, 0.220f, 0.216f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_CheckMark,      ImVec4(0.851f, 0.467f, 0.341f, 1.0f));
}
inline void popCheckboxStyle() { ImGui::PopStyleColor(4); }

// ── Editable DragFloat ────────────────────────────────────────────────────────
// Behaves like ImGui::DragFloat but:
//   • Single left-click → starts drag (normal)
//   • Ctrl + left-click → opens text-input box so you can type the exact value
//   • Double-click      → also opens text-input box (ImGui built-in)
//
// We achieve this by passing ImGuiSliderFlags_AlwaysClamp so typed values are
// clamped, and by checking for a Ctrl+Click ourselves to activate the input.
// ImGui already handles Ctrl+Click natively on DragFloat — we just need to make
// sure the flag is set globally and document it.
//
// Usage: drop-in replacement for ImGui::DragFloat

inline bool DragFloat(const char* label, float* v,
                      float speed = 1.0f,
                      float vMin  = 0.0f,
                      float vMax  = 0.0f,
                      const char* fmt   = "%.3f",
                      ImGuiSliderFlags extraFlags = 0)
{
    // ImGuiSliderFlags_AlwaysClamp keeps typed values within [vMin, vMax].
    // Without a flag, Ctrl+Click already works in ImGui — we just ensure
    // the user can always type by not passing NoInput.
    ImGuiSliderFlags flags = extraFlags | ImGuiSliderFlags_AlwaysClamp;
    return ImGui::DragFloat(label, v, speed, vMin, vMax, fmt, flags);
}

inline bool DragFloat3(const char* label, float* v,
                       float speed = 1.0f,
                       float vMin  = 0.0f,
                       float vMax  = 0.0f,
                       const char* fmt   = "%.3f",
                       ImGuiSliderFlags extraFlags = 0)
{
    ImGuiSliderFlags flags = extraFlags | ImGuiSliderFlags_AlwaysClamp;
    return ImGui::DragFloat3(label, v, speed, vMin, vMax, fmt, flags);
}

inline bool DragInt(const char* label, int* v,
                    float speed = 1.0f,
                    int vMin    = 0,
                    int vMax    = 0,
                    const char* fmt   = "%d",
                    ImGuiSliderFlags extraFlags = 0)
{
    ImGuiSliderFlags flags = extraFlags | ImGuiSliderFlags_AlwaysClamp;
    return ImGui::DragInt(label, v, speed, vMin, vMax, fmt, flags);
}

// ── Editable SliderFloat ─────────────────────────────────────────────────────
// Same as DragFloat but rendered as a slider.
// Ctrl+Click opens text input (ImGui built-in for SliderFloat too).
inline bool SliderFloat(const char* label, float* v,
                        float vMin, float vMax,
                        const char* fmt   = "%.3f",
                        ImGuiSliderFlags extraFlags = 0)
{
    ImGuiSliderFlags flags = extraFlags | ImGuiSliderFlags_AlwaysClamp;
    return ImGui::SliderFloat(label, v, vMin, vMax, fmt, flags);
}

inline bool SliderInt(const char* label, int* v,
                      int vMin, int vMax,
                      const char* fmt   = "%d",
                      ImGuiSliderFlags extraFlags = 0)
{
    ImGuiSliderFlags flags = extraFlags | ImGuiSliderFlags_AlwaysClamp;
    return ImGui::SliderInt(label, v, vMin, vMax, fmt, flags);
}

// ── Tooltip helper ────────────────────────────────────────────────────────────
// Shows a tooltip with a hint about Ctrl+Click to type values.
inline void dragEditTooltip() {
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
        ImGui::BeginTooltip();
        ImGui::TextDisabled("Drag to change  •  Ctrl+Click to type");
        ImGui::EndTooltip();
    }
}

}  // namespace UIHelpers
