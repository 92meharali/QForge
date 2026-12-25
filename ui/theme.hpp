#pragma once

#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numbers>

// Controls are black and white. Color is reserved for data: hue is phase, heat is magnitude.
namespace theme {
inline bool light = false;

// Grays are written for the dark theme. The light one mirrors them, slightly stronger to keep contrast.
inline ImU32 gray(int v) {
    if (light) v = 255 - std::min(255, v * 11 / 10);
    return IM_COL32(v, v, v, 255);
}

inline ImU32 paper, ink, text, muted, dim, line, fill;

inline void set_light(bool on) {
    light = on;
    paper = gray(0);
    ink = gray(255);
    text = gray(237);
    muted = gray(145);
    dim = gray(84);
    line = gray(38);
    fill = gray(20);
}

// The two sides of a graph partition.
constexpr ImU32 side_zero = IM_COL32(124, 92, 255, 255);
constexpr ImU32 side_one = IM_COL32(255, 158, 64, 255);

inline ImU32 fade(ImU32 c, int alpha) {
    return (c & ~IM_COL32_A_MASK) | (static_cast<ImU32>(alpha) << IM_COL32_A_SHIFT);
}

inline ImU32 mix(ImU32 a, ImU32 b, float t) {
    t = std::clamp(t, 0.f, 1.f);
    const ImVec4 x = ImGui::ColorConvertU32ToFloat4(a), y = ImGui::ColorConvertU32ToFloat4(b);
    return ImGui::ColorConvertFloat4ToU32(
        {x.x + (y.x - x.x) * t, x.y + (y.y - x.y) * t, x.z + (y.z - x.z) * t, x.w + (y.w - x.w) * t});
}

// Bright hues vanish on white, so the light theme darkens them until a thin line stays readable.
inline ImU32 legible(ImU32 c) {
    if (!light) return c;
    ImVec4 v = ImGui::ColorConvertU32ToFloat4(c);
    const float luminance =
        .2126f * std::pow(v.x, 2.2f) + .7152f * std::pow(v.y, 2.2f) + .0722f * std::pow(v.z, 2.2f);
    const float k = std::min(1.f, std::pow(.24f / std::max(luminance, 1e-4f), 1 / 2.2f));
    return ImGui::ColorConvertFloat4ToU32({v.x * k, v.y * k, v.z * k, v.w});
}

// Cyclic: 0 is cyan, pi/2 violet, pi red, -pi/2 green.
inline ImU32 phase(float angle) {
    float hue = angle / (2 * std::numbers::pi_v<float>) + .5f;
    hue -= std::floor(hue);
    ImVec4 c{0, 0, 0, 1};
    ImGui::ColorConvertHSVtoRGB(hue, light ? .85f : .66f, 1, c.x, c.y, c.z);
    return legible(ImGui::ColorConvertFloat4ToU32(c));
}

// Dark violet through magenta and orange to yellow, with lightness rising throughout.
inline ImU32 heat(float t) {
    constexpr ImU32 stops[] = {IM_COL32(24, 10, 110, 255),  IM_COL32(84, 2, 163, 255),
                               IM_COL32(139, 10, 165, 255), IM_COL32(185, 50, 137, 255),
                               IM_COL32(219, 92, 104, 255), IM_COL32(244, 136, 73, 255),
                               IM_COL32(254, 188, 43, 255), IM_COL32(240, 249, 60, 255)};
    constexpr int last = static_cast<int>(std::size(stops)) - 1;
    const float x = std::clamp(t, 0.f, 1.f) * last;
    const int i = std::min(static_cast<int>(x), last - 1);
    return mix(stops[i], stops[i + 1], x - i);
}

inline void push_selected() {
    ImGui::PushStyleColor(ImGuiCol_Button, ink);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, gray(215));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, gray(180));
    ImGui::PushStyleColor(ImGuiCol_Text, paper);
}

inline void pop_selected() { ImGui::PopStyleColor(4); }

// Stays readable on any part of a heatmap.
inline void marker(ImDrawList* dl, ImVec2 at, float radius, ImU32 c = ink) {
    dl->AddCircleFilled(at, radius + 2, paper);
    dl->AddCircleFilled(at, radius, c);
}
}  // namespace theme
