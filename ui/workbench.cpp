#include "workbench.hpp"
#include "app.hpp"
#include "qaoa_view.hpp"
#include "vqe_view.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>

namespace {
namespace ui = ImGui;
using Gate = qsim::GateKind;
constexpr ImU32 mint = IM_COL32(92, 233, 193, 255);
constexpr ImU32 blue = IM_COL32(114, 183, 255, 255);
constexpr ImU32 violet = IM_COL32(192, 158, 255, 255);
constexpr ImU32 amber = IM_COL32(255, 193, 113, 255);
constexpr ImU32 coral = IM_COL32(255, 136, 135, 255);
constexpr ImU32 ink = IM_COL32(13, 18, 26, 255);
constexpr ImU32 panel = IM_COL32(22, 30, 41, 255);
constexpr ImU32 edge = IM_COL32(47, 63, 79, 255);
constexpr ImU32 muted = IM_COL32(157, 177, 197, 255);
constexpr ImU32 bright = IM_COL32(234, 241, 248, 255);
constexpr float tau = 2 * std::numbers::pi_v<float>;
ImFont *mono, *heading;

ImVec4 color(ImU32 c) { return ui::ColorConvertU32ToFloat4(c); }

ImU32 tint(Gate k) {
    if (k == Gate::Measure || k == Gate::Barrier) return amber;
    if (qsim::gate_info(k).num_qubits > 1) return blue;
    if (qsim::gate_info(k).is_parametric) return violet;
    if (k == Gate::S || k == Gate::T || k == Gate::Sdg || k == Gate::Tdg) return amber;
    return mint;
}

void caption(const char* str) {
    ui::PushFont(mono);
    ui::TextColored(color(muted), "%s", str);
    ui::PopFont();
}

bool action(const char* text, bool active = false, ImVec2 size = {}) {
    if (active) {
        ui::PushStyleColor(ImGuiCol_Button, mint);
        ui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(146, 255, 220, 255));
        ui::PushStyleColor(ImGuiCol_ButtonActive, blue);
        ui::PushStyleColor(ImGuiCol_Text, ink);
    }
    const bool pressed = ui::Button(text, size);
    if (active) ui::PopStyleColor(4);
    return pressed;
}

void tip(const char* message) {
    if (ui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) ui::SetTooltip("%s", message);
}

void gate_tip(Gate kind, double p1, double p2, double p3) {
    if (!ui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) return;
    const auto& info = qsim::gate_info(kind);
    ui::BeginTooltip();
    ui::TextColored(color(tint(kind)), "%s", info.name);
    ui::TextUnformatted(info.tooltip);
    if (info.is_parametric) ui::Text("Angle  %.5f rad", p1);
    ui::TextDisabled("%s", qsim::gate_matrix_display(kind, p1, p2, p3).c_str());
    ui::EndTooltip();
}

void angles(double& theta, double& phi, double& lambda, bool full) {
    auto slider = [](const char* name, double& value) {
        float v = static_cast<float>(value);
        ui::SetNextItemWidth(-60);
        if (ui::SliderFloat(name, &v, -tau, tau, "%.4f", ImGuiSliderFlags_AlwaysClamp)) value = v;
    };
    slider("Theta", theta);
    if (full) {
        slider("Phi", phi);
        slider("Lambda", lambda);
    }
}

void palette(AppState& a) {
    caption("GATE LIBRARY");
    constexpr Gate gates[] = {Gate::H,    Gate::X,   Gate::Y,       Gate::Z,      Gate::S,   Gate::T,
                              Gate::Sdg,  Gate::Tdg, Gate::Rx,      Gate::Ry,     Gate::Rz,  Gate::U,
                              Gate::CNOT, Gate::CZ,  Gate::SWAP,    Gate::CCX,    Gate::CRx, Gate::CRy,
                              Gate::CRz,  Gate::I,   Gate::Measure, Gate::Barrier};
    const float w = (ui::GetContentRegionAvail().x - 3 * 6) / 4;
    ui::PushFont(mono);
    for (int i = 0; i < IM_ARRAYSIZE(gates); ++i) {
        if (i % 4) ui::SameLine(0, 6);
        const auto k = gates[i];
        bool selected = !a.eraser_mode && a.selected_gate == k;
        ui::PushStyleColor(ImGuiCol_Text, selected ? ink : tint(k));
        ui::PushStyleColor(ImGuiCol_Button, selected ? tint(k) : IM_COL32(34, 46, 61, 255));
        ui::PushStyleColor(ImGuiCol_ButtonHovered, selected ? tint(k) : edge);
        if (ui::Button(qsim::gate_info(k).symbol, {w, 32})) {
            a.selected_gate = k;
            a.eraser_mode = false;
            a.cancel_placement();
            a.status_message = a.pending_message();
        }
        ui::PopStyleColor(3);
        gate_tip(k, a.rotation_param, a.phi, a.lambda);
    }
    ui::PopFont();
    ui::SameLine(0, 6);
    if (action("Eraser", a.eraser_mode, {-1, 32})) {
        a.eraser_mode = !a.eraser_mode;
        a.cancel_placement();
        a.status_message = a.pending_message();
    }
    if (!a.eraser_mode && qsim::gate_info(a.selected_gate).is_parametric)
        angles(a.rotation_param, a.phi, a.lambda, a.selected_gate == Gate::U);

    ui::Spacing();
    ui::Separator();
    caption("REGISTER");
    int n = a.circuit.num_qubits;
    ui::SetNextItemWidth(-65);
    if (ui::InputInt("Qubits", &n, 1, 1)) a.set_num_qubits(n);
    int initial = static_cast<int>(a.initial_state);
    ui::SetNextItemWidth(-65);
    if (ui::Combo("Initial", &initial, "All zero\0All one\0q0 plus\0")) {
        a.initial_state = static_cast<qsim::InitialStatePreset>(initial);
        a.sync_simulator();
    }
    if (ui::Checkbox("Auto-run on edit", &a.auto_run_on_edit) && a.auto_run_on_edit)
        a.seek(a.simulator.total_steps());
    if (ui::Checkbox("Collapse on measure", &a.collapse_on_measure)) a.sync_simulator();
    tip("Each M gate picks a single outcome. Shots sample the displayed state.");
    ui::Spacing();
    ui::Separator();
    caption("QUICK START");
    for (auto [name, stem] : {std::pair{"Bell pair", "bell_phi_plus"},
                              {"GHZ state", "ghz_3"},
                              {"Interference", "interference"},
                              {"Grover search", "grover_2"}})
        if (ui::Button(name, {-1, 0})) a.load_example(stem);
    if (ui::Button("All examples...", {-1, 0})) a.show_preset_browser = true;
}

void draw_gate(ImDrawList* dl, const qsim::CircuitOp& op, float x, float first, float dy) {
    auto y = [&](int q) { return first + q * dy; };
    const auto k = op.kind;
    const auto& info = qsim::gate_info(k);
    const ImU32 c = tint(k);
    int target = op.qubit;
    if (info.num_qubits >= 2) {
        target = op.qubit2;
        dl->AddLine({x, y(op.qubit)}, {x, y(target)}, c, 2);
        if (k == Gate::SWAP) {
            for (int q : {op.qubit, target}) {
                dl->AddLine({x - 8, y(q) - 8}, {x + 8, y(q) + 8}, c, 2.5f);
                dl->AddLine({x - 8, y(q) + 8}, {x + 8, y(q) - 8}, c, 2.5f);
            }
            return;
        }
        dl->AddCircleFilled({x, y(op.qubit)}, 5.5f, c);
        if (k == Gate::CCX) {
            target = op.qubit3;
            dl->AddLine({x, y(op.qubit2)}, {x, y(target)}, c, 2);
            dl->AddCircleFilled({x, y(op.qubit2)}, 5.5f, c);
        }
        if (k == Gate::CNOT || k == Gate::CCX) {
            dl->AddCircleFilled({x, y(target)}, 13, ink);
            dl->AddCircle({x, y(target)}, 13, c, 32, 2);
            dl->AddLine({x - 9, y(target)}, {x + 9, y(target)}, c, 2);
            dl->AddLine({x, y(target) - 9}, {x, y(target) + 9}, c, 2);
            return;
        }
    }
    const float cy = y(target);
    const char* label = info.symbol + (info.num_qubits == 2 ? 1 : 0);
    dl->AddRectFilled({x - 18, cy - 15}, {x + 18, cy + 15}, c, 5);
    dl->AddText({x - ui::CalcTextSize(label).x / 2, cy - ui::GetFontSize() / 2}, ink, label);
}

void circuit_grid(AppState& a, float height) {
    ui::PushStyleColor(ImGuiCol_ChildBg, ink);
    ui::BeginChild("wires", {-1, height}, ImGuiChildFlags_Border, ImGuiWindowFlags_HorizontalScrollbar);
    ui::PushFont(mono);
    const auto start = ui::GetCursorScreenPos();
    const int n = a.circuit.num_qubits;
    const int cols = a.time_columns();
    const float dx = std::clamp((ui::GetContentRegionAvail().x - 56) / cols, 66.f, 125.f);
    const float dy = 48;
    const float first = start.y + 43;
    const float left = start.x + 50;
    const float right = left + cols * dx;
    const auto highlight = a.simulator.highlight_column();
    auto* dl = ui::GetWindowDrawList();
    for (int q = 0; q < n; ++q) {
        float y = first + q * dy;
        dl->AddLine({left, y}, {right, y}, IM_COL32(63, 83, 103, 255), 1.5f);
        dl->AddText({start.x + 6, y - 8}, q == a.inspected_qubit ? mint : bright,
                    ("q" + std::to_string(q)).c_str());
        ui::SetCursorScreenPos({start.x, y - 18});
        ui::PushID(q);
        if (ui::InvisibleButton("wire", {42, 36})) a.inspected_qubit = q;
        tip("Inspect this qubit");
        ui::PopID();
    }
    static qsim::CircuitOp edit;
    bool open_editor = false;
    for (int col = 0; col < cols; ++col) {
        const float x = left + (col + .5f) * dx;
        if (x < dl->GetClipRectMin().x - dx || x > dl->GetClipRectMax().x + dx) continue;
        ui::PushID(col);
        const bool active = highlight == col;
        if (active)
            dl->AddRectFilled({x - 26, start.y}, {x + 26, first + (n - 1) * dy + 21},
                              IM_COL32(88, 230, 191, 24), 5);
        char text[16];
        std::snprintf(text, sizeof(text), "%02d", col + 1);
        dl->AddText({x - 8, start.y + 2}, active ? mint : muted, text);
        ui::SetCursorScreenPos({x - 20, start.y});
        if (ui::InvisibleButton("jump", {40, 20})) {
            int step = 0;
            for (const auto& op : a.circuit.ordered_gates())
                if (op.column <= col) ++step;
            a.seek(step);
        }
        tip("Jump to the end of this column");
        for (int q = 0; q < n; ++q) {
            const float y = first + q * dy;
            ui::PushID(q);
            ui::SetCursorScreenPos({x - dx / 2, y - 21});
            ui::InvisibleButton("cell", {dx, 42});
            const auto op = a.circuit.op_at(q, col);
            const bool pending = a.pending_column == col && (a.pending_qubit == q || a.pending_qubit2 == q);
            dl->AddCircleFilled({x, y}, pending ? 6 : 3, pending ? blue : IM_COL32(76, 97, 116, 255));
            if (ui::IsItemHovered()) {
                dl->AddRect({x - 22, y - 19}, {x + 22, y + 19}, a.eraser_mode ? coral : mint, 5);
                if (op)
                    gate_tip(op->kind, op->param1, op->param2, op->param3);
                else
                    tip(a.pending_message().c_str());
            }
            if (ui::IsItemClicked(ImGuiMouseButton_Right)) a.erase_at(q, col);
            if (ui::IsItemClicked()) {
                if (op && !a.eraser_mode) {
                    a.cancel_placement();
                    edit = *op;
                    open_editor = true;
                } else
                    a.place_gate(q, col);
            }
            ui::PopID();
        }
        ui::PopID();
    }
    for (const auto& op : a.circuit.ops) draw_gate(dl, op, left + (op.column + .5f) * dx, first, dy);
    ui::SetCursorScreenPos({start.x, start.y});
    ui::Dummy({right - start.x, 19 + n * dy});
    ui::PopFont();
    if (open_editor) ui::OpenPopup("Inspect gate");
    if (ui::BeginPopup("Inspect gate")) {
        const auto& info = qsim::gate_info(edit.kind);
        ui::TextColored(color(tint(edit.kind)), "%s   /   column %d", info.name, edit.column + 1);
        ui::PushTextWrapPos(305);
        ui::TextUnformatted(info.tooltip);
        ui::PopTextWrapPos();
        ui::Dummy({290, 1});
        if (info.is_parametric) {
            angles(edit.param1, edit.param2, edit.param3, edit.kind == Gate::U);
            if (action("Apply", true)) {
                for (auto& op : a.circuit.ops)
                    if (op.id == edit.id) op = edit;
                a.commit_edit();
                ui::CloseCurrentPopup();
            }
            ui::SameLine();
            if (ui::Button("Sweep angle")) {
                a.sweep_gate_id = edit.id;
                a.sweep.clear();
                a.analysis_tab = 1;
                ui::CloseCurrentPopup();
            }
            ui::SameLine();
        }
        if (ui::Button("Delete")) {
            a.erase_at(edit.qubit, edit.column);
            ui::CloseCurrentPopup();
        }
        ui::EndPopup();
    }
    ui::EndChild();
    ui::PopStyleColor();
}

bool choose_qubit(const char* id, int& q, int count, bool readout = false) {
    auto label = [&](int wire) {
        return (readout ? "P(q" : "q") + std::to_string(wire) + (readout ? " = 1)" : "");
    };
    int original = q;
    if (ui::BeginCombo(id, label(q).c_str())) {
        for (int i = 0; i < count; ++i) {
            if (ui::Selectable(label(i).c_str(), i == q)) q = i;
        }
        ui::EndCombo();
    }
    return original != q;
}

void inspector(AppState& a) {
    caption("QUBIT INSPECTOR");
    ui::SameLine();
    ui::SetNextItemWidth(-1);
    choose_qubit("##inspect", a.inspected_qubit, a.circuit.num_qubits);
    const auto view = qsim::compute_qubit_view(a.simulator.state(), a.inspected_qubit);
    const float r = std::clamp((ui::GetContentRegionAvail().y - 124) / 2, 48.f, 102.f);
    const ImVec2 pos = ui::GetCursorScreenPos();
    const ImVec2 center{pos.x + ui::GetContentRegionAvail().x / 2, pos.y + r + 15};
    auto* dl = ui::GetWindowDrawList();
    static float azimuth = .68f;
    ui::InvisibleButton("orbit", {-1, 2 * r + 30});
    if (ui::IsItemActive()) azimuth += ui::GetIO().MouseDelta.x * .015f;
    tip("Drag to rotate the Bloch sphere. The arrow shows this qubit's reduced state.");
    auto project = [&](float x, float y, float z) {
        return ImVec2{center.x + r * (y * std::cos(azimuth) - x * std::sin(azimuth)),
                      center.y + r * (.36f * (x * std::cos(azimuth) + y * std::sin(azimuth)) - .933f * z)};
    };
    dl->AddCircleFilled(center, r, ink, 96);
    dl->AddCircle(center, r, IM_COL32(85, 115, 143, 255), 96, 1.5f);
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j <= 80; ++j) {
            float t = j * tau / 80, c = std::cos(t), s = std::sin(t);
            dl->PathLineTo(i == 0 ? project(0, c, s) : i == 1 ? project(c, 0, s) : project(c, s, 0));
        }
        dl->PathStroke(i == 2 ? IM_COL32(72, 96, 122, 255) : edge, ImDrawFlags_Closed, 1);
    }
    for (int i = 0; i < 3; ++i) {
        auto axis = [&](float v) { return project(i == 0 ? v : 0, i == 1 ? v : 0, i == 2 ? v : 0); };
        dl->AddLine(axis(-1), axis(1), IM_COL32(89, 117, 145, 255));
        auto label = axis(1.13f);
        dl->AddText({label.x - 4, label.y - 8}, muted, i == 0 ? "X" : i == 1 ? "Y" : "Z");
    }
    const auto tip_pos = project(view.bloch_x, view.bloch_y, view.bloch_z);
    dl->AddCircleFilled(center, 3, bright);
    dl->AddLine(center, tip_pos, mint, 3);
    dl->AddCircleFilled(tip_pos, 10, IM_COL32(92, 233, 193, 45));
    dl->AddCircleFilled(tip_pos, 5, mint);
    ui::PushFont(mono);
    auto rounded = [](double x) { return std::abs(x) < .005 ? 0.0 : x; };
    ui::TextColored(color(mint), "X %+.2f  Y %+.2f  Z %+.2f", rounded(view.bloch_x), rounded(view.bloch_y),
                    rounded(view.bloch_z));
    ui::PopFont();
    ui::Separator();
    ui::Text("P(1)");
    ui::SameLine(130);
    ui::Text("%.2f%%", 100 * view.prob_one);
    ui::Text("Entanglement");
    ui::SameLine(130);
    ui::Text("%.3f bits", qsim::entanglement_entropy(view));
    tip("Entropy between this qubit and the rest of the pure register, from 0 to 1 bit.");
}

void copy_csv(GLFWwindow* window, AppState& a, const std::string& csv) {
    glfwSetClipboardString(window, csv.c_str());
    a.status_message = "Copied CSV to the clipboard.";
}

void distribution(AppState& a, GLFWwindow* window) {
    const auto& state = a.simulator.state();
    const bool sampled = !a.shot_histogram.empty();
    const float width = ui::GetContentRegionAvail().x;
    const bool wide = width >= 505;
    if (ui::Checkbox("Hide < 0.1%", &a.filter_probs)) a.settings.filter_probs = a.filter_probs;
    ui::SameLine();
    if (action(a.reference ? "Unpin" : "Pin state")) {
        if (a.reference)
            a.reference.reset();
        else
            a.reference = state;
    }
    tip("Keep this state as a reference. Fidelity is 1 for identical states up to global phase.");
    if (a.reference) {
        ui::SameLine();
        ui::TextColored(color(amber), "Fidelity %.4f", qsim::fidelity(state, *a.reference));
    }
    if (wide)
        ui::SameLine(width - 72);
    else
        ui::SameLine();
    if (ui::Button("Copy CSV")) copy_csv(window, a, qsim::state_csv(state, a.shot_histogram));

    std::vector<int> counts(state.size());
    for (auto [i, count] : a.shot_histogram) counts[i] = count;
    const auto probs = a.simulator.nonzero_probabilities(a.filter_probs ? .001 : 0);
    if (probs.empty()) ui::TextDisabled("All probabilities are below the filter threshold.");
    const float table_h = std::max(100.f, ui::GetContentRegionAvail().y - 65);
    if (ui::BeginTable("readout", 3 + wide + sampled, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg,
                       {-1, table_h})) {
        ui::TableSetupScrollFreeze(0, 1);
        ui::TableSetupColumn("Basis", ImGuiTableColumnFlags_WidthFixed,
                             12 + std::max(4, state.num_qubits() + 2) * 8);
        ui::TableSetupColumn("Probability", ImGuiTableColumnFlags_WidthStretch);
        ui::TableSetupColumn("Phase", ImGuiTableColumnFlags_WidthFixed, 72);
        if (wide) ui::TableSetupColumn("Amplitude", ImGuiTableColumnFlags_WidthFixed, 125);
        if (sampled) ui::TableSetupColumn("Count", ImGuiTableColumnFlags_WidthFixed, 54);
        ui::TableHeadersRow();
        ui::PushFont(mono);
        ImGuiListClipper clip;
        clip.Begin(static_cast<int>(probs.size()));
        while (clip.Step())
            for (int row = clip.DisplayStart; row < clip.DisplayEnd; ++row) {
                const auto [index, p] = probs[row];
                const auto amp = state.amplitudes()[index];
                const float phase = std::arg(amp);
                ui::TableNextRow(0, 27);
                ui::TableNextColumn();
                ui::TextColored(color(p > 1e-12 ? bright : muted), "%s",
                                qsim::basis_label(index, state.num_qubits()).c_str());
                tip(("Amplitude  " + std::to_string(amp.real()) + " + i(" + std::to_string(amp.imag()) + ")")
                        .c_str());
                ui::TableNextColumn();
                auto* dl = ui::GetWindowDrawList();
                ImVec2 pos = ui::GetCursorScreenPos();
                const float w = ui::GetContentRegionAvail().x - 66;
                if (w > 8) {
                    dl->AddRectFilled({pos.x, pos.y + 4}, {pos.x + w, pos.y + 11}, edge, 2);
                    if (p > 1e-12)
                        dl->AddRectFilled({pos.x, pos.y + 4}, {pos.x + w * float(p), pos.y + 11}, mint, 2);
                    if (sampled) {
                        float x = pos.x + w * counts[index] / a.shot_count;
                        dl->AddLine({x, pos.y + 1}, {x, pos.y + 14}, amber, 2);
                    }
                    if (a.reference) {
                        float x = pos.x + w * a.reference->probability(index);
                        dl->AddLine({x, pos.y + 2}, {x, pos.y + 13}, violet, 2);
                    }
                    ui::SetCursorPosX(ui::GetCursorPosX() + w + 4);
                }
                ui::Text("%6.2f%%", p * 100);
                ui::TableNextColumn();
                if (p > 1e-12) {
                    pos = ui::GetCursorScreenPos();
                    ImVec2 mid{pos.x + 8, pos.y + 7};
                    dl->AddCircle(mid, 7, violet, 16);
                    dl->AddLine(mid, {mid.x + 6 * std::cos(phase), mid.y - 6 * std::sin(phase)}, violet, 2);
                    ui::SetCursorPosX(ui::GetCursorPosX() + 21);
                    ui::Text("%+.0f°", phase * 360 / tau);
                } else
                    ui::TextDisabled("-");
                if (wide) {
                    ui::TableNextColumn();
                    ui::Text("%.3f%+.3fi", amp.real(), amp.imag());
                }
                if (sampled) {
                    ui::TableNextColumn();
                    ui::TextColored(color(amber), "%d", counts[index]);
                }
            }
        ui::PopFont();
        ui::EndTable();
    }
    ui::SetNextItemWidth(78);
    if (ui::InputInt("Shots", &a.shot_count, 0)) {
        a.shot_count = std::clamp(a.shot_count, 1, 100000);
        a.shot_histogram.clear();
    }
    ui::SameLine();
    if (ui::Checkbox("Seed", &a.fixed_seed)) a.shot_histogram.clear();
    if (a.fixed_seed) {
        ui::SameLine();
        ui::SetNextItemWidth(65);
        if (ui::InputInt("##seed", &a.seed, 0)) a.shot_histogram.clear();
    }
    ui::SameLine();
    if (action("Sample", true)) a.run_shots();
    ui::TextDisabled("%s%s%s", sampled ? "Gold = sample   " : "", a.reference ? "Purple = reference   " : "",
                     a.collapse_on_measure ? "Single trajectory" : "Z basis   /   q0 is the leftmost bit");
}

void sweep_panel(AppState& a, GLFWwindow* window) {
    qsim::CircuitOp* selected = nullptr;
    for (auto& op : a.circuit.ops) {
        if (qsim::gate_info(op.kind).is_parametric && (!selected || op.id == a.sweep_gate_id)) selected = &op;
    }
    if (!selected) {
        ui::TextWrapped(
            "Add a rotation or U gate, or open the interference example to explore a phase sweep.");
        if (ui::Button("Open interference")) {
            a.load_example("interference");
            a.analysis_tab = 1;
        }
        return;
    }
    if (a.collapse_on_measure && std::any_of(a.circuit.ops.begin(), a.circuit.ops.end(),
                                             [](const auto& op) { return op.kind == Gate::Measure; })) {
        ui::TextWrapped("Disable collapse on measure to sweep exact probabilities.");
        return;
    }
    auto name = [](const auto& op) {
        return std::string(qsim::gate_info(op.kind).symbol) + "   q" + std::to_string(op.qubit) +
               "   /   col " + std::to_string(op.column + 1);
    };
    ui::SetNextItemWidth(158);
    if (ui::BeginCombo("##rotation", name(*selected).c_str())) {
        for (auto& op : a.circuit.ops)
            if (qsim::gate_info(op.kind).is_parametric) {
                if (ui::Selectable(name(op).c_str(), selected == &op)) {
                    selected = &op;
                    a.sweep.clear();
                }
            }
        ui::EndCombo();
    }
    a.sweep_gate_id = selected->id;
    ui::SameLine();
    ui::SetNextItemWidth(106);
    if (choose_qubit("##readout", a.sweep_qubit, a.circuit.num_qubits, true)) a.sweep.clear();
    ui::SameLine();
    if (a.sweep.empty())
        a.sweep = qsim::sweep_rotation(a.circuit, a.initial_state, selected->id, a.sweep_qubit);
    if (ui::Button("Copy CSV")) copy_csv(window, a, qsim::sweep_csv(a.sweep, a.sweep_qubit));
    const auto origin = ui::GetCursorScreenPos();
    const float w = ui::GetContentRegionAvail().x - 64;
    const float h = std::max(96.f, ui::GetContentRegionAvail().y - 90);
    auto* dl = ui::GetWindowDrawList();
    auto xy = [&](float t, float p) { return ImVec2{origin.x + 39 + w * t, origin.y + 13 + h * (1 - p)}; };
    for (int i = 0; i <= 4; ++i) {
        const float t = i * .25f;
        dl->AddLine(xy(t, 0), xy(t, 1), edge);
        dl->AddLine(xy(0, t), xy(1, t), edge);
        const char* labels[] = {"-2pi", "-pi", "0", "pi", "2pi"};
        dl->AddText({xy(t, 0).x - 8, xy(t, 0).y + 5}, muted, labels[i]);
    }
    dl->AddText({origin.x, origin.y + 5}, muted, "1.0");
    dl->AddText({origin.x, origin.y + h + 5}, muted, "0.0");
    const int last = static_cast<int>(a.sweep.size()) - 1;
    for (int i = 0; i <= last; ++i) dl->PathLineTo(xy(float(i) / last, a.sweep[i].probability_one));
    dl->PathStroke(mint, 0, 2.5f);
    ui::InvisibleButton("curve", {-1, h + 38});
    const bool hover = ui::IsItemHovered();
    const int idx =
        hover ? std::clamp(int(std::round((ui::GetMousePos().x - origin.x - 39) * last / w)), 0, last) : 0;
    const auto point = a.sweep[idx];
    const bool apply = ui::IsItemClicked();
    if (std::abs(selected->param1) <= tau) {
        const float t = (selected->param1 / tau + 1) * .5;
        dl->AddLine(xy(t, 0), xy(t, 1), violet, 1.5f);
    }
    if (hover) {
        dl->AddCircleFilled(xy(float(idx) / last, point.probability_one), 5, amber);
        ui::TextColored(color(amber), "Preview  %+.4f rad    P(1) %.2f%%", point.angle,
                        point.probability_one * 100);
    } else {
        ui::TextColored(color(violet), "Current  %+.4f rad", selected->param1);
        if (a.simulator.at_end()) {
            ui::SameLine();
            ui::Text("P(1) %.2f%%", 100 * (1 - a.simulator.state().prob_qubit_zero(a.sweep_qubit)));
        }
    }
    ui::TextDisabled("Click a point to apply its angle. The curve uses the full circuit.");
    if (apply) {
        selected->param1 = point.angle;
        a.commit_edit();
        a.seek(a.simulator.total_steps());
    }
}

void circuit_panel(AppState& a, float h) {
    ui::BeginChild("circuit", {-1, h}, ImGuiChildFlags_Border);
    const float width = ui::GetContentRegionAvail().x;
    ui::PushFont(heading);
    ui::PushClipRect(ui::GetCursorScreenPos(),
                     {ui::GetCursorScreenPos().x + width - 281, ui::GetCursorScreenPos().y + 30}, true);
    ui::TextUnformatted(a.circuit_name.c_str());
    ui::PopClipRect();
    ui::PopFont();
    if (!a.circuit_description.empty()) tip(a.circuit_description.c_str());
    ui::SameLine(std::min(width - 255, ui::CalcTextSize(a.circuit_name.c_str()).x * 1.4f + 21));
    ui::TextDisabled("  %d gates    /    depth %d", a.circuit.gate_count(), a.circuit.depth());
    ui::SameLine(width - 100);
    if (ui::Button("Undo")) a.undo();
    ui::SameLine();
    if (ui::Button("Redo")) a.redo();
    circuit_grid(a, ui::GetContentRegionAvail().y - 38);
    int step = a.simulator.current_step(), last = a.simulator.total_steps();
    if (ui::Button("Reset")) a.seek(0);
    ui::SameLine();
    if (ui::Button("< Back")) a.seek(step - 1);
    ui::SameLine();
    if (ui::Button("Step >")) a.seek(step + 1);
    ui::SameLine();
    if (action("Run", true)) {
        if (a.simulator.at_end()) a.simulator.reset();
        a.seek(last);
    }
    ui::SameLine();
    ui::SetNextItemWidth(-103);
    float progress = static_cast<float>(step);
    ui::PushStyleVar(ImGuiStyleVar_GrabMinSize, 14);
    if (ui::SliderFloat("##timeline", &progress, 0, float(last), "", ImGuiSliderFlags_NoInput))
        a.seek(static_cast<int>(std::round(progress)));
    ui::PopStyleVar();
    ui::SameLine();
    ui::TextDisabled("Step %d / %d", a.simulator.current_step(), last);
    ui::EndChild();
}

void editor(AppState& a, GLFWwindow* window) {
    if (!ui::GetIO().WantTextInput && !ui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) {
        if (ui::IsKeyPressed(ImGuiKey_Escape)) {
            a.cancel_placement();
            a.eraser_mode = false;
            a.status_message = a.pending_message();
        }
        if ((ui::GetIO().KeyCtrl || ui::GetIO().KeySuper) && ui::IsKeyPressed(ImGuiKey_Z))
            ui::GetIO().KeyShift ? a.redo() : a.undo();
    }
    ui::BeginChild("palette", {219, 0}, ImGuiChildFlags_Border);
    palette(a);
    ui::EndChild();
    ui::SameLine();
    ui::BeginChild("workspace");
    const float h = ui::GetContentRegionAvail().y;
    const bool wide = ui::GetContentRegionAvail().x >= 856;
    const float top = std::clamp(150.f + a.circuit.num_qubits * 48.f, 252.f, std::max(252.f, h - 350));
    circuit_panel(a, top);
    const float bottom = std::max(335.f, h - top - ui::GetStyle().ItemSpacing.y);
    ui::BeginChild("results", {wide ? -300.f : -1.f, bottom}, ImGuiChildFlags_Border);
    if (action("State vector", a.analysis_tab == 0)) a.analysis_tab = 0;
    ui::SameLine();
    if (action("Angle sweep", a.analysis_tab == 1)) a.analysis_tab = 1;
    ui::Separator();
    if (a.analysis_tab == 0)
        distribution(a, window);
    else
        sweep_panel(a, window);
    ui::EndChild();
    if (wide) ui::SameLine();
    ui::BeginChild("inspector", {-1, bottom}, ImGuiChildFlags_Border);
    inspector(a);
    ui::EndChild();
    ui::EndChild();
}
}  // namespace

void setup_workbench() {
    auto& io = ui::GetIO();
    ImFontConfig cfg;
    cfg.RasterizerDensity = 2;
    auto font = [&](const char* file, float size) {
        auto path = std::filesystem::path(resource_dir()) / file;
        if (std::filesystem::is_regular_file(path))
            if (auto* f = io.Fonts->AddFontFromFileTTF(path.string().c_str(), size, &cfg)) return f;
        return io.Fonts->AddFontDefault();
    };
    io.FontDefault = font("Roboto-Medium.ttf", 16);
    mono = font("Cousine-Regular.ttf", 15);
    heading = font("Roboto-Medium.ttf", 22);
    auto& style = ui::GetStyle();
    style.WindowPadding = {14, 12};
    style.FramePadding = {10, 6};
    style.ItemSpacing = {9, 7};
    style.CellPadding = {5, 5};
    style.WindowBorderSize = 0;
    style.ScrollbarSize = 10;
    style.FrameRounding = 5;
    style.ChildRounding = 8;
    style.PopupRounding = 6;
    style.GrabRounding = 3;
    auto* c = style.Colors;
    c[ImGuiCol_WindowBg] = color(ink);
    c[ImGuiCol_MenuBarBg] = color(ink);
    c[ImGuiCol_ChildBg] = color(panel);
    c[ImGuiCol_PopupBg] = color(panel);
    c[ImGuiCol_Text] = color(bright);
    c[ImGuiCol_TextDisabled] = color(muted);
    c[ImGuiCol_Border] = c[ImGuiCol_Separator] = color(edge);
    c[ImGuiCol_FrameBg] = color(IM_COL32(33, 45, 59, 255));
    c[ImGuiCol_Button] = color(IM_COL32(40, 54, 71, 255));
    c[ImGuiCol_Header] = c[ImGuiCol_TableHeaderBg] = color(IM_COL32(32, 44, 58, 255));
    c[ImGuiCol_ButtonHovered] = c[ImGuiCol_HeaderHovered] = color(IM_COL32(51, 75, 97, 255));
    c[ImGuiCol_ButtonActive] = c[ImGuiCol_HeaderActive] = color(IM_COL32(39, 93, 97, 255));
    c[ImGuiCol_CheckMark] = c[ImGuiCol_SliderGrab] = color(mint);
    c[ImGuiCol_SliderGrabActive] = color(blue);
}

void draw_workbench(AppState& a, GLFWwindow* window) {
    auto pos = ui::GetCursorScreenPos();
    auto* dl = ui::GetWindowDrawList();
    const float width = ui::GetContentRegionAvail().x;
    draw_phi_logo(dl, {pos.x + 17, pos.y + 17}, 12, mint, 3);
    dl->AddText(heading, 22, {pos.x + 40, pos.y + 5}, bright, "QForge");
    ui::Dummy({142, 34});
    for (auto [text, tab] : {std::pair{"Circuit", AppTab::CircuitEditor},
                             {"VQE Studio", AppTab::VQEStudio},
                             {"QAOA MaxCut", AppTab::QAOAStudio}}) {
        ui::SameLine();
        if (action(text, a.current_tab == tab, {112, 34})) a.current_tab = tab;
    }
    ui::SameLine(width - 175);
    if (ui::Button("+ New", {78, 34})) a.replace_circuit({}, "Untitled");
    ui::SameLine();
    if (ui::Button("Examples", {94, 34})) a.show_preset_browser = true;
    ui::Spacing();
    ui::BeginChild("content", {-1, -30});
    if (a.current_tab == AppTab::CircuitEditor)
        editor(a, window);
    else {
        const float w = ui::GetContentRegionAvail().x - 12;
        if (a.current_tab == AppTab::VQEStudio)
            draw_vqe_studio(a, w, w >= 1070);
        else
            draw_qaoa_studio(a, w, w >= 1070);
    }
    ui::EndChild();
    ui::Separator();
    ui::TextColored(color(mint), "LOCAL");
    ui::SameLine();
    if (a.current_tab == AppTab::CircuitEditor)
        ui::TextDisabled("%s", a.status_message.c_str());
    else
        ui::TextDisabled("Run the optimizer, then send its best circuit to the editor for inspection.");
    tip(a.status_message.c_str());
}
