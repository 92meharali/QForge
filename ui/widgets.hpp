#pragma once

#include "theme.hpp"

#include "qsim/optimizer.hpp"
#include "qsim/simulator.hpp"

#include <functional>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

// Drawing shared by the circuit workbench and the two optimizer studios.
namespace kit {
constexpr ImVec2 pane_padding{18, 14};
constexpr float tau = 2 * std::numbers::pi_v<float>;

extern ImFont *mono, *reading, *heading, *big;
extern float azimuth;  // shared by every Bloch sphere
extern bool easing;    // true while any eased value is still moving
extern float choice_height;

enum EaseKey : ImGuiID {
    EaseBar = 0x10000,
    EaseGate = 0x20000,
    EaseBloch = 0x30000,
    EaseColumn = 0x40000,
    EaseTab = 0x50000,
    EaseTimeline = 0x60000,
    EaseMeter = 0x70000,
    EaseSolution = 0x80000,
    EaseGuide = 0x90000
};

// Eased values are purely visual: text and simulator state always show the exact result.
float ease(ImGuiID key, float target, float initial, float epsilon = .002f);

void load_fonts();
ImVec4 color(ImU32 c);

// Unicode when the loaded font has it, plain ASCII otherwise.
const char* symbol(ImWchar code, const char* utf8, const char* plain);
const char* pi();
const char* theta();
std::string ket(std::string label);
std::string angle_text(double radians);

void hline(ImVec2 from, float width);
void vline(ImVec2 from, float height);
void divide();
void caption(const char* str);
void title(const char* str, const char* detail = nullptr);
void tip(const char* message);
bool action(const char* text, bool active = false, ImVec2 size = {});
bool choice(const char* label, bool selected, bool enabled = true);
bool theme_button();  // square, one frame high
// The guide's mascot, a dot in a wizard cap. Sleeps when disabled and sparkles while the guide is on.
bool wizard(const char* name, const char* detail, bool enabled, bool on, ImVec2 size);
float button_width(const char* text);
void align_right(float width);
void corner(float width, float title_height);  // right end of the pane's title line
bool combo(const char* id, const char* preview);  // ImGui::BeginCombo with a slim chevron
void area(ImDrawList* dl, ImVec2 from, ImVec2 to, float floor, ImU32 c);  // one slice under a curve
int tabs(ImGuiID id, std::initializer_list<const char*> labels, int current, float h);

template <typename Body>
void pane(const char* id, ImVec2 pos, ImVec2 size, Body body) {
    ImGui::SetCursorScreenPos(pos);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, pane_padding);
    ImGui::BeginChild(id, size, ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PopStyleVar();
    body();
    ImGui::EndChild();
}

// A studio: setup on the left, a header, then views two by two that stack when narrow. An odd last view
// takes the full width. The bottom row is as tall as `strip`, or shares the space when that is 0.
struct Studio {
    std::function<void()> setup, head;
    std::vector<std::function<void()>> views;
    float strip = 0;
};
void studio(const char* id, const Studio& parts);

struct Metric {
    const char* label;
    std::string value;
    ImU32 color = theme::ink;
};
void metrics(std::initializer_list<Metric> items);

using Grid = std::vector<std::vector<double>>;
using History = std::vector<qsim::StepRecord>;

struct Axis {
    std::string name;
    double min, max;
    int parameter;
};

std::pair<double, double> range(const Grid& grid);

// Grid values sit on the vertices, so shading between them is linear interpolation of real samples.
void heatmap(const Grid& grid, const Axis& x, const Axis& y, const History& history, bool wrap,
             const char* quantity, ImVec2 size);

// Plots sign * cost, colored on the same scale as the landscape next to it.
void convergence(const History& history, double sign, double target, const char* target_name,
                 std::pair<double, double> scale, ImVec2 size);

void bloch(ImDrawList* dl, ImVec2 center, float r, const qsim::QubitView& view, ImGuiID key, bool labels);
}  // namespace kit
