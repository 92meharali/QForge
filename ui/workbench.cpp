#include "workbench.hpp"
#include "account.hpp"
#include "app.hpp"
#include "explain.hpp"
#include "gate_art.hpp"
#include "guide.hpp"
#include "qaoa_view.hpp"
#include "vqe_view.hpp"
#include "util.hpp"
#include "widgets.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <string>
#include <tuple>
#include <utility>

namespace {
namespace ui = ImGui;
using Gate = qsim::GateKind;
using namespace kit;
using theme::paper;
using theme::dim;
using theme::gray;
using theme::muted;
using theme::ink;
constexpr float sidebar = 232;
constexpr float guide_width = 300;
constexpr float wizard_strip = 76;  // the wizard's place at the bottom left
constexpr float header = 46;

void gate_tip(Gate kind, double p1, double p2, double p3) {
    if (!ui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) return;
    const auto& info = qsim::gate_info(kind);
    ui::BeginTooltip();
    ui::TextColored(color(ink), "%s", info.name);
    ui::TextUnformatted(info.tooltip);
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

bool gate_key(const char* label, bool selected, ImVec2 size) {
    if (selected)
        theme::push_selected();
    else
        ui::PushStyleColor(ImGuiCol_Button, theme::fill);
    const bool pressed = ui::Button(label, size);
    if (selected)
        theme::pop_selected();
    else
        ui::PopStyleColor();
    return pressed;
}

// Describes the gate under the mouse, or the selected one, so the keys need no tooltips.
void gate_card(AppState& a, std::optional<Gate> hovered, bool eraser_hovered) {
    divide();
    const bool erase = eraser_hovered || (a.eraser_mode && !hovered);
    const Gate kind = hovered.value_or(a.selected_gate);
    const auto& info = qsim::gate_info(kind);
    ui::PushFont(heading);
    ui::TextUnformatted(erase ? "Erase" : info.name);
    ui::PopFont();
    ui::PushStyleColor(ImGuiCol_Text, muted);
    ui::TextWrapped("%s", erase ? "Click a gate to remove it. Right-click works any time." : info.tooltip);
    ui::PopStyleColor();
    if (!erase && info.is_parametric && kind == a.selected_gate)
        angles(a.rotation_param, a.phi, a.lambda, kind == Gate::U);
}

void palette(AppState& a) {
    constexpr float space = 4;
    // Keys grow with the window. The rest is captions and the card with up to three angles.
    const float room = ui::GetContentRegionAvail().y - 5 * 23 - 200;
    const float height = std::clamp(std::floor(room / 7) - 7, 28.f, 54.f);
    const float full = ui::GetContentRegionAvail().x;
    std::optional<Gate> hovered;
    ui::PushStyleVar(ImGuiStyleVar_FramePadding, {2, 4});
    ui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0);
    auto choose = [&](Gate kind, bool eraser) {
        a.selected_gate = kind;
        a.eraser_mode = eraser;
        a.cancel_placement();
        a.status_message = a.pending_message();
    };
    auto row = [&](const char* title, std::initializer_list<Gate> gates, int columns, bool words = false) {
        if (title) caption(title);
        const float w = (full - space * static_cast<float>(columns - 1)) / static_cast<float>(columns);
        int i = 0;
        for (const Gate k : gates) {
            if (i++) ui::SameLine(0, space);
            const char* label = words ? qsim::gate_info(k).name : art::label(k);
            if (gate_key(label, !a.eraser_mode && a.selected_gate == k, {w, height})) choose(k, false);
            if (ui::IsItemHovered()) hovered = k;
        }
        return w;
    };
    row("Basic", {Gate::H, Gate::X, Gate::Y, Gate::Z}, 4);
    row("Phase", {Gate::S, Gate::T, Gate::Sdg, Gate::Tdg}, 4);
    row("Rotate", {Gate::Rx, Gate::Ry, Gate::Rz, Gate::U}, 4);
    row("Two or more qubits", {Gate::CNOT, Gate::CZ, Gate::CCX, Gate::SWAP}, 4);
    ui::SetCursorPosY(ui::GetCursorPosY() - 3);
    row(nullptr, {Gate::CRx, Gate::CRy, Gate::CRz}, 3);
    row("Other", {Gate::Measure, Gate::Barrier}, 2, true);
    ui::SetCursorPosY(ui::GetCursorPosY() - 3);
    const float half = row(nullptr, {Gate::I}, 2, true);
    ui::SameLine(0, space);
    if (gate_key("Erase", a.eraser_mode, {half, height})) choose(a.selected_gate, !a.eraser_mode);
    const bool eraser_hovered = ui::IsItemHovered();
    ui::PopStyleVar(2);
    gate_card(a, hovered, eraser_hovered);
}

// The gate that a click on this empty cell would place, or the next control of a multi-qubit gate.
void preview_gate(const AppState& a, ImDrawList* dl, int q, int col, float x, const art::Wires& wires) {
    const ImU32 ghost = gray(130);
    const int needed = qsim::gate_info(a.selected_gate).num_qubits;
    qsim::CircuitOp op{a.selected_gate, col, q, -1, -1, 0, 0, 0, 0};
    if (needed > 1) {
        const int placed = a.pending_qubit2 ? 2 : a.pending_qubit ? 1 : 0;
        if (placed && (a.pending_column != col || a.pending_qubit == q || a.pending_qubit2 == q)) return;
        if (placed < needed - 1) {
            if (placed) dl->AddLine({x, wires.y(*a.pending_qubit)}, {x, wires.y(q)}, ghost, 1.5f);
            dl->AddCircleFilled({x, wires.y(q)}, 5 * wires.scale, ghost);
            return;
        }
        op.qubit = *a.pending_qubit;
        op.qubit2 = needed == 3 ? *a.pending_qubit2 : q;
        op.qubit3 = needed == 3 ? q : -1;
    }
    art::gate(dl, op, x, wires, ghost);
}

void circuit_grid(AppState& a, float height, float dy) {
    ui::BeginChild("wires", {0, height}, 0, ImGuiWindowFlags_HorizontalScrollbar);
    const auto start = ui::GetCursorScreenPos();
    const int n = a.circuit.num_qubits;
    const int cols = a.time_columns();
    constexpr float meter = 104;
    const float room = ui::GetContentRegionAvail().x;
    const float limit = start.x + ui::GetScrollX() + room - meter;
    const float scale = std::clamp(dy / 48, .85f, 1.4f);
    const float dx = std::clamp((room - 36 - meter) / cols, 46 * scale, 190.f);
    const float first = start.y + 24 + 20 * scale;
    const art::Wires wires{first, dy, scale};
    const float half = std::min(21 * scale, dy / 2);
    const float left = start.x + 34;
    const float right = left + cols * dx;
    // In the guide the current gate is ringed, later gates are faint and clicks move the guide.
    const bool guided = a.guide_stage >= 0;
    const auto order = a.circuit.steps();
    const qsim::Step* current =
        guided && a.guide_stage > 0 && a.guide_stage <= static_cast<int>(order.size()) ? &order[a.guide_stage - 1] : nullptr;
    auto stage_of = [&](int id) {
        for (std::size_t i = 0; i < order.size(); ++i)
            for (const auto& op : order[i].ops)
                if (op.id == id) return static_cast<int>(i) + 1;
        return 0;
    };
    auto highlight = a.simulator.highlight_column();
    if (guided) highlight = current ? std::optional<int>(current->column) : std::nullopt;
    static int scrolled = -1;
    if (scrolled != a.guide_stage && (current || a.guide_stage == 0))
        ui::SetScrollX(current ? std::max(0.f, (static_cast<float>(current->column) + .5f) * dx - (room - meter) / 2) : 0);
    scrolled = a.guide_stage;
    auto* dl = ui::GetWindowDrawList();
    ui::PushClipRect(ui::GetWindowPos(), {limit, ui::GetWindowPos().y + ui::GetWindowHeight()}, true);
    if (highlight) {
        const float x = left + (ease(EaseColumn, float(*highlight), float(*highlight)) + .5f) * dx;
        dl->AddRectFilled({x - 26 * scale, start.y}, {x + 26 * scale, first + (n - 1) * dy + 23 * scale}, gray(26), 3);
    }
    for (int q = 0; q < n; ++q) {
        float y = first + q * dy;
        dl->AddLine({left, y}, {right, y}, dim, 1);
        dl->AddText({start.x, y - 8}, q == a.inspected_qubit ? ink : muted, ("q" + std::to_string(q)).c_str());
        ui::SetCursorScreenPos({start.x, y - 18});
        ui::PushID(q);
        if (ui::InvisibleButton("wire", {32, 36})) a.inspected_qubit = q;
        ui::PopID();
    }
    static qsim::CircuitOp edit;
    bool open_editor = false;
    for (int col = 0; col < cols; ++col) {
        const float x = left + (col + .5f) * dx;
        if (x < dl->GetClipRectMin().x - dx || x > dl->GetClipRectMax().x + dx) continue;
        ui::PushID(col);
        const auto number = std::to_string(col + 1);
        dl->AddText({x - ui::CalcTextSize(number.c_str()).x / 2, start.y + 3}, highlight == col ? ink : gray(120),
                    number.c_str());
        ui::SetCursorScreenPos({x - 20, start.y});
        if (ui::InvisibleButton("jump", {40, 20})) {
            int step = 0;
            for (const auto& each : order)
                if (each.column <= col) ++step;
            guided ? a.guide_to(step) : a.seek(step);
        }
        tip("Jump here");
        for (int q = 0; q < n; ++q) {
            const float y = first + q * dy;
            ui::PushID(q);
            const auto op = a.circuit.op_at(q, col);
            // A closed block can be clicked anywhere, also between its wires.
            const float reach = op && a.circuit.closed_block(*op) >= 0 ? dy / 2 : half;
            ui::SetCursorScreenPos({x - dx / 2, y - reach});
            ui::InvisibleButton("cell", {dx, 2 * reach});
            const bool pending = a.pending_column == col && (a.pending_qubit == q || a.pending_qubit2 == q);
            dl->AddCircleFilled({x, y}, pending ? 5 : 1.5f, pending ? ink : dim);
            if (ui::IsItemHovered()) {
                const float bx = 22 * scale, by = 20 * scale;
                if (op)
                    dl->AddRect({x - bx, y - by}, {x + bx, y + by}, a.eraser_mode ? muted : ink, 3);
                else if (!a.eraser_mode && !guided)
                    preview_gate(a, dl, q, col, x, wires);
                if (a.eraser_mode && op) dl->AddLine({x - bx, y + by}, {x + bx, y - by}, muted);
                if (const int block = op ? a.circuit.closed_block(*op) : -1; block >= 0)
                    tip((a.circuit.blocks[block].name + (guided ? "" : "\nClick to open it")).c_str());
                else if (op)
                    gate_tip(op->kind, op->param1, op->param2, op->param3);
            }
            if (guided) {
                if (const int stage = op ? stage_of(op->id) : 0; stage && ui::IsItemClicked()) a.guide_to(stage);
                ui::PopID();
                continue;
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
    art::gates(dl, a.circuit, [&](int c) { return left + (static_cast<float>(c) + .5f) * dx; }, dx, wires,
               [&](const auto& op) { return guided && stage_of(op.id) > a.guide_stage ? gray(90) : ink; });
    if (current) {
        auto [top, low] = qsim::gate_span(current->ops[0]);
        if (current->block >= 0) std::tie(top, low) = a.circuit.block_span(current->block);
        const float x = left + (current->column + .5f) * dx, by = 21 * scale;
        const float bx = current->block >= 0 ? std::max(23 * scale, std::min(dx / 2, 53 * scale)) : 23 * scale;
        dl->AddRect({x - bx, wires.y(top) - by}, {x + bx, wires.y(low) + by}, ink, 5, 0, 2);
    }
    ui::SetCursorScreenPos({start.x, start.y});
    ui::Dummy({right - start.x + meter, first - start.y + (n - 1) * dy + 24 * scale});
    ui::PopClipRect();
    dl->AddText({limit + 16, start.y + 3}, gray(120), "P(1)");
    for (int q = 0; q < n; ++q) {
        const float y = first + q * dy, x = limit + 16, w = 40;
        const float p = std::max(0.f, static_cast<float>(a.simulator.qubit_view(q).prob_one));
        const float shown = ease(EaseMeter + q, p, p);
        const bool lit = q == a.inspected_qubit;
        dl->AddRectFilled({x, y - 2}, {x + w, y + 2}, gray(38));
        if (shown > .001f) dl->AddRectFilled({x, y - 2}, {x + std::max(2.f, w * shown), y + 2}, lit ? ink : gray(170));
        char text[8];
        std::snprintf(text, sizeof(text), "%.0f%%", 100 * p);
        dl->AddText({x + w + 8, y - 8}, lit ? ink : muted, text);
        ui::SetCursorScreenPos({x - 6, y - 18});
        ui::PushID(q);
        if (ui::InvisibleButton("meter", {meter - 12, 36})) a.inspected_qubit = q;
        tip("Chance of reading 1");
        ui::PopID();
    }
    if (open_editor) ui::OpenPopup("Inspect gate");
    if (ui::BeginPopup("Inspect gate")) {
        const auto& info = qsim::gate_info(edit.kind);
        const int closed = a.circuit.closed_block(edit), around = closed < 0 ? edit.block : -1;
        if (closed >= 0) {
            const auto inside = std::count_if(a.circuit.ops.begin(), a.circuit.ops.end(), [&](const auto& op) { return a.circuit.inside(op, closed); });
            ui::TextUnformatted(a.circuit.blocks[closed].name.c_str());
            ui::SameLine();
            ui::TextDisabled("%d gates", static_cast<int>(inside));
            if (action("Open", true)) {
                a.set_block(closed, true);
                ui::CloseCurrentPopup();
            }
            ui::SameLine();
            if (ui::Button("Delete")) {
                a.erase_at(edit.qubit, edit.column);
                ui::CloseCurrentPopup();
            }
            ui::EndPopup();
            ui::EndChild();
            return;
        }
        ui::TextUnformatted(info.name);
        ui::SameLine();
        ui::TextDisabled("column %d", edit.column + 1);
        ui::PushTextWrapPos(305);
        ui::TextUnformatted(info.tooltip);
        ui::PopTextWrapPos();
        ui::Dummy({290, 1});
        const int ready = edit.kind == Gate::Measure || edit.kind == Gate::Barrier ? 0 : qsim::measured_before(a.circuit, edit);
        if (ready || edit.if_mask) {
            const auto now = explain::condition(edit);
            ui::SetNextItemWidth(-60);
            if (combo("Run if", now.empty() ? "Always" : now.c_str())) {
                if (ui::Selectable("Always", !edit.if_mask)) edit.if_mask = edit.if_ones = 0;
                for (int q = 0; ready >> q; ++q)
                    for (int bit : {1, 0}) {
                        auto choice = edit;
                        choice.if_mask = 1 << q;
                        choice.if_ones = bit << q;
                        if ((ready >> q & 1) && ui::Selectable(explain::condition(choice).c_str(), edit.if_mask == choice.if_mask && edit.if_ones == choice.if_ones))
                            edit = choice;
                    }
                ui::EndCombo();
            }
            tip("Only runs when that qubit was measured with this result");
        }
        if (info.is_parametric) {
            const auto old = edit;
            angles(edit.param1, edit.param2, edit.param3, edit.kind == Gate::U);
            // An angle set by hand stops following the sliders.
            if (edit.param1 != old.param1) edit.formula[0].clear();
            if (edit.param2 != old.param2) edit.formula[1].clear();
            if (edit.param3 != old.param3) edit.formula[2].clear();
        }
        if (info.is_parametric || ready || edit.if_mask) {
            if (action("Apply", true)) {
                for (auto& op : a.circuit.ops)
                    if (op.id == edit.id) op = edit;
                a.commit_edit();
                ui::CloseCurrentPopup();
            }
            ui::SameLine();
            if (info.is_parametric && ui::Button("Sweep angle")) {
                a.sweep_gate_id = edit.id;
                a.sweep.clear();
                a.analysis_tab = 1;
                ui::CloseCurrentPopup();
            }
            if (info.is_parametric) ui::SameLine();
        }
        if (ui::Button("Delete")) {
            a.erase_at(edit.qubit, edit.column);
            ui::CloseCurrentPopup();
        }
        if (around >= 0) {
            ui::SameLine();
            if (ui::Button(("Close " + a.circuit.blocks[around].name).c_str())) {
                a.set_block(around, false);
                ui::CloseCurrentPopup();
            }
        }
        ui::EndPopup();
    }
    ui::EndChild();
}

bool choose_qubit(const char* id, int& q, int count, bool readout = false) {
    auto label = [&](int wire) {
        return (readout ? "P(q" : "q") + std::to_string(wire) + (readout ? " = 1)" : "");
    };
    int original = q;
    if (combo(id, label(q).c_str())) {
        for (int i = 0; i < count; ++i) {
            if (ui::Selectable(label(i).c_str(), i == q)) q = i;
        }
        ui::EndCombo();
    }
    return original != q;
}

void inspector(AppState& a) {
    ui::AlignTextToFramePadding();
    ui::TextUnformatted("Qubit");
    align_right(76);
    ui::SetNextItemWidth(76);
    choose_qubit("##inspect", a.inspected_qubit, a.circuit.num_qubits);
    const auto view = a.simulator.qubit_view(a.inspected_qubit);
    const float r = std::clamp((ui::GetContentRegionAvail().y - 130) / 2, 48.f, 112.f);
    const ImVec2 pos = ui::GetCursorScreenPos();
    const ImVec2 center{pos.x + ui::GetContentRegionAvail().x / 2, pos.y + r + 22};
    ui::InvisibleButton("orbit", {-1, 2 * r + 46});
    if (ui::IsItemActive()) azimuth += ui::GetIO().MouseDelta.x * .015f;
    tip("Drag to rotate");
    bloch(ui::GetWindowDrawList(), center, r, view, 0, true);

    auto rounded = [](double x) { return std::abs(x) < .005 ? 0.0 : x; };
    auto row = [](const char* name, const char* format, auto... values) {
        char text[64];
        std::snprintf(text, sizeof(text), format, values...);
        caption(name);
        ui::PushFont(mono);
        align_right(ui::CalcTextSize(text).x);
        ui::TextUnformatted(text);
        ui::PopFont();
    };
    row("X  Y  Z", "%+.2f %+.2f %+.2f", rounded(view.bloch_x), rounded(view.bloch_y), rounded(view.bloch_z));
    if (a.simulator.mixed()) {
        row("Mixed", "%.3f", 1 - std::hypot(view.bloch_x, view.bloch_y, view.bloch_z));
        tip("0 is a pure state. 1 means this qubit has no definite direction.");
    } else {
        row("Entanglement", "%.3f bits", qsim::entanglement_entropy(view));
        tip("How linked this qubit is to the others, from 0 to 1.");
    }
}

void copy_csv(GLFWwindow* window, AppState& a, const std::string& csv) {
    glfwSetClipboardString(window, csv.c_str());
    a.status_message = "Copied.";
}

void distribution(AppState& a, GLFWwindow* window) {
    const auto& state = a.simulator.state();
    const bool sampled = !a.shot_histogram.empty();
    if (a.simulator.approximate())
        caption("Too many measurement paths to keep exactly. Later measurements are sampled.");
    const bool amplitudes = a.settings.show_amplitudes && ui::GetContentRegionAvail().x >= 505;
    std::vector<int> counts(state.size());
    for (auto [i, count] : a.shot_histogram) counts[i] = count;
    // States at zero fold into one line. Pinned ones stay so the difference is visible.
    auto probs = a.simulator.nonzero_probabilities(0);
    auto empty = [&](int i, double p) { return p <= 1e-12 && !(a.reference && a.reference->probability(i) > 1e-12); };
    const auto zeros = std::count_if(probs.begin(), probs.end(), [&](const auto& s) { return empty(s.first, s.second); });
    bool& open = a.settings.show_zero_states;
    if (zeros && !open) std::erase_if(probs, [&](const auto& s) { return empty(s.first, s.second); });
    // A wide register can have more answers than the table can usefully list.
    int hidden = 0;
    if (probs.size() > 256) {
        hidden = static_cast<int>(probs.size()) - 256;
        probs.resize(256);
    }
    const int listed = static_cast<int>(probs.size()), rows = listed + (zeros > 0) + (hidden > 0);

    const float table_h = std::max(90.f, ui::GetContentRegionAvail().y - ui::GetFrameHeight() - 12);
    // A short list spreads over the free space.
    const float row_h = std::clamp(std::floor((table_h - 32) / static_cast<float>(rows)), 27.f, rows < 5 ? 66.f : 46.f);
    const float shift = (row_h - 27) / 2, thick = 2 + shift / 3;
    if (ui::BeginTable("readout", 3 + amplitudes + sampled, ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerH,
                       {-1, table_h})) {
        ui::TableSetupScrollFreeze(0, 1);
        ui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthFixed, 12 + std::max(4, state.num_qubits() + 2) * 9);
        ui::TableSetupColumn("Probability", ImGuiTableColumnFlags_WidthStretch);
        ui::TableSetupColumn("Phase", ImGuiTableColumnFlags_WidthFixed, 72);
        if (amplitudes) ui::TableSetupColumn("Amplitude", ImGuiTableColumnFlags_WidthFixed, 132);
        if (sampled) ui::TableSetupColumn("Count", ImGuiTableColumnFlags_WidthFixed, 54);
        ui::PushStyleColor(ImGuiCol_Text, muted);
        ui::TableNextRow(ImGuiTableRowFlags_Headers);
        for (int c = 0; c < ui::TableGetColumnCount(); ++c) {
            ui::TableSetColumnIndex(c);
            ui::TableHeader(ui::TableGetColumnName(c));
            if (c == 0) tip("q0 is the leftmost digit");
            if (c == 1) tip("The bar's color is the phase");
        }
        ui::PopStyleColor();
        ui::PushFont(mono);
        auto cell = [&] {
            ui::TableNextColumn();
            ui::SetCursorPosY(ui::GetCursorPosY() + shift);
        };
        ImGuiListClipper clip;
        clip.Begin(rows);
        while (clip.Step())
            for (int row = clip.DisplayStart; row < clip.DisplayEnd; ++row) {
                ui::TableNextRow(0, row_h);
                if (row >= listed) {
                    ui::TableNextColumn();
                    const bool zeros_row = zeros > 0 && row == listed;
                    if (zeros_row && ui::Selectable("##zeros", false, ImGuiSelectableFlags_SpanAllColumns, {0, row_h - 10}))
                        open = !open;
                    cell();
                    ui::PushFont(nullptr);
                    if (zeros_row)
                        ui::TextDisabled(open ? "Hide the %d at 0%%" : "%d more at 0%%", static_cast<int>(zeros));
                    else
                        ui::TextDisabled("%d smaller ones not shown", hidden);
                    ui::PopFont();
                    continue;
                }
                const auto [index, p] = probs[row];
                const auto amp = state.amplitudes()[index];
                const float phase = std::arg(amp);
                const bool present = p > 1e-12;
                const bool mixed = a.simulator.mixed();
                const ImU32 hue = present ? (mixed ? ink : theme::phase(phase)) : dim;
                if (!present) ui::PushStyleColor(ImGuiCol_Text, gray(120));
                cell();
                ui::TextUnformatted(ket(qsim::basis_label(index, state.num_qubits())).c_str());
                if (ui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
                    ui::SetTooltip("Amplitude  %.4f%+.4fi", amp.real(), amp.imag());
                cell();
                auto* dl = ui::GetWindowDrawList();
                ImVec2 pos = ui::GetCursorScreenPos();
                const float w = ui::GetContentRegionAvail().x - 64;
                if (w > 8) {
                    const float mid = pos.y + 8;
                    dl->AddRectFilled({pos.x, mid - thick}, {pos.x + w, mid + thick}, gray(34));
                    const float shown = ease(EaseBar + ImGuiID(index), float(p), 0, .0005f);
                    if (shown > 0)
                        dl->AddRectFilled({pos.x, mid - thick}, {pos.x + std::max(2.f, w * shown), mid + thick}, hue);
                    if (sampled && (present || counts[index])) {
                        const float x = pos.x + w * counts[index] / a.shot_count;
                        dl->AddRectFilled({x - 2, mid - thick - 5}, {x + 2, mid + thick + 5}, paper);
                        dl->AddRectFilled({x - 1, mid - thick - 5}, {x + 1, mid + thick + 5}, ink);
                    }
                    if (a.reference) {
                        const float x = pos.x + w * static_cast<float>(a.reference->probability(index));
                        dl->AddCircleFilled({x, mid}, 4.5f, paper);
                        dl->AddCircle({x, mid}, 4.5f, ink, 20, 1.5f);
                    }
                    ui::SetCursorPosX(ui::GetCursorPosX() + w + 8);
                }
                ui::Text("%5.1f%%", p * 100);
                cell();
                if (present && !mixed) {
                    pos = ui::GetCursorScreenPos();
                    ImVec2 mid{pos.x + 8, pos.y + 8};
                    dl->AddCircle(mid, 7, dim, 24);
                    dl->AddLine(mid, {mid.x + 7 * std::cos(phase), mid.y - 7 * std::sin(phase)}, hue, 2);
                    ui::SetCursorPosX(ui::GetCursorPosX() + 21);
                    ui::Text("%.0f°", phase < -3.133f ? 180.f : std::round(phase * 360 / tau) + 0.f);
                } else
                    ui::TextUnformatted("-");
                if (amplitudes) {
                    cell();
                    if (mixed) ui::TextUnformatted("-");
                    else ui::Text("%.3f%+.3fi", amp.real(), amp.imag());
                }
                if (sampled) {
                    cell();
                    ui::Text("%d", counts[index]);
                }
                if (!present) ui::PopStyleColor();
            }
        ui::PopFont();
        ui::EndTable();
    }
    if (action("Sample", true)) a.run_shots();
    ui::SameLine();
    ui::SetNextItemWidth(68);
    if (ui::InputInt("shots", &a.shot_count, 0)) {
        a.shot_count = std::clamp(a.shot_count, 1, 100000);
        a.shot_histogram.clear();
    }
    // The marks on the bars, explained only while they are there.
    auto* dl = ui::GetWindowDrawList();
    auto legend = [&](const char* name, bool ring) {
        ui::SameLine(0, 18);
        ui::AlignTextToFramePadding();
        const ImVec2 at = ui::GetCursorScreenPos();
        const float mid = at.y + ui::GetFrameHeight() / 2;
        if (ring)
            dl->AddCircle({at.x + 5, mid}, 4.5f, ink, 20, 1.5f);
        else
            dl->AddRectFilled({at.x + 4, mid - 7}, {at.x + 6, mid + 7}, ink);
        ui::SetCursorPosX(ui::GetCursorPosX() + 15);
        caption(name);
    };
    if (sampled) legend("sampled", false);
    if (a.reference) legend("pinned", true);
    align_right(button_width("Copy CSV"));
    if (ui::Button("Copy CSV")) copy_csv(window, a, qsim::state_csv(state, a.shot_histogram));
}

void all_qubits(AppState& a) {
    ui::BeginChild("spheres");
    const int n = a.circuit.num_qubits;
    const float full = ui::GetContentRegionAvail().x;
    const float tall = ui::GetContentRegionAvail().y;
    // The arrangement with the largest spheres wins.
    int columns = 1;
    float w = 0, h = 0, r = 0;
    for (int c = 1; c <= n && full / c >= 104; ++c) {
        const float cw = full / c, ch = std::max(124.f, tall / std::ceil(static_cast<float>(n) / c) - 1);
        const float fit = std::min(cw - 24, ch - 62) / 2;
        if (fit <= r) continue;
        columns = c;
        w = cw;
        h = ch;
        r = fit;
    }
    const ImVec2 at = ui::GetCursorScreenPos();
    auto* dl = ui::GetWindowDrawList();
    for (int q = 0; q < n; ++q) {
        const ImVec2 p{at.x + w * (q % columns), at.y + h * (q / columns)};
        const ImVec2 center{p.x + w / 2, p.y + r + 10};
        const auto view = a.simulator.qubit_view(q);
        ui::SetCursorScreenPos(p);
        ui::PushID(q);
        if (ui::InvisibleButton("sphere", {w, h})) a.inspected_qubit = q;
        const bool lit = ui::IsItemHovered() || q == a.inspected_qubit;
        if (ui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
            ui::SetTooltip("x %+.2f   y %+.2f   z %+.2f", view.bloch_x, view.bloch_y, view.bloch_z);
        if (ui::IsItemActive()) azimuth += ui::GetIO().MouseDelta.x * .015f;
        ui::PopID();
        bloch(dl, center, r, view, 16 + 4 * q, false);
        char text[48];
        std::snprintf(text, sizeof(text), "q%d", q);
        dl->AddText({center.x - ui::CalcTextSize(text).x / 2, center.y + r + 8}, lit ? ink : muted, text);
        if (a.simulator.mixed())
            std::snprintf(text, sizeof(text), "%.2f mixed", 1 - std::hypot(view.bloch_x, view.bloch_y, view.bloch_z));
        else
            std::snprintf(text, sizeof(text), "%.2f entangled", qsim::entanglement_entropy(view));
        dl->AddText({center.x - ui::CalcTextSize(text).x / 2, center.y + r + 25}, muted, text);
    }
    ui::EndChild();
}

void pin_state(AppState& a) {
    const auto& state = a.simulator.state();
    const char* label = a.reference ? "Unpin" : "Pin state";
    char fidelity[32] = "";
    const bool comparable = a.reference && !a.simulator.mixed() && !a.reference_mixed;
    if (comparable)
        std::snprintf(fidelity, sizeof(fidelity), "Fidelity %.4f", qsim::fidelity(state, *a.reference));
    else if (a.reference)
        std::snprintf(fidelity, sizeof(fidelity), "Mixed");
    align_right(button_width(label) + (a.reference ? ui::CalcTextSize(fidelity).x + 12 : 0));
    if (a.reference) {
        ui::AlignTextToFramePadding();
        ui::TextUnformatted(fidelity);
        ui::SameLine(0, 12);
    }
    if (ui::Button(label)) {
        if (a.reference) {
            a.reference.reset();
            a.reference_mixed = false;
        } else {
            a.reference = state;
            a.reference_mixed = a.simulator.mixed();
        }
    }
    tip(!a.reference ? "Keep this state to compare with later ones"
                     : comparable ? "Fidelity is 1 when both states match"
                                  : "A mixed state has no phases, so fidelity is not shown. The rings mark the pinned chances.");
}

void sweep_panel(AppState& a, GLFWwindow* window) {
    qsim::CircuitOp* selected = nullptr;
    for (auto& op : a.circuit.ops) {
        if (qsim::gate_info(op.kind).is_parametric && (!selected || op.id == a.sweep_gate_id)) selected = &op;
    }
    if (!selected) {
        caption("Sweeps need a rotation gate.");
        if (ui::Button("Open an example")) {
            a.load_example("interference");
            a.analysis_tab = 1;
        }
        return;
    }
    if (a.collapse_on_measure && std::any_of(a.circuit.ops.begin(), a.circuit.ops.end(),
                                             [](const auto& op) { return op.kind == Gate::Measure; })) {
        caption("Turn off Collapse on measure in Setup to use sweeps.");
        return;
    }
    if (a.gate_error > 0 || qsim::reuses_measured_qubit(a.circuit)) {
        caption("Sweeps need a circuit with no gate error, and no gate after a measurement on the same qubit.");
        return;
    }
    auto name = [](const auto& op) {
        return std::string(qsim::gate_info(op.kind).symbol) + " on q" + std::to_string(op.qubit) + ", column " +
               std::to_string(op.column + 1);
    };
    ui::SetNextItemWidth(170);
    if (combo("##rotation", name(*selected).c_str())) {
        for (auto& op : a.circuit.ops)
            if (qsim::gate_info(op.kind).is_parametric) {
                ui::PushID(op.id);
                if (ui::Selectable(name(op).c_str(), selected == &op)) {
                    selected = &op;
                    a.sweep.clear();
                }
                ui::PopID();
            }
        ui::EndCombo();
    }
    a.sweep_gate_id = selected->id;
    ui::SameLine();
    ui::SetNextItemWidth(110);
    if (choose_qubit("##readout", a.sweep_qubit, a.circuit.num_qubits, true)) a.sweep.clear();
    if (a.sweep.empty())
        a.sweep = qsim::sweep_rotation(a.circuit, a.initial_state, selected->id, a.sweep_qubit);
    if (ui::GetContentRegionAvail().x > 0 && ui::GetContentRegionMax().x >= 640) {
        ui::SameLine(0, 18);
        ui::AlignTextToFramePadding();
        ui::TextDisabled("Now at %.2f rad", selected->param1);
    }
    align_right(button_width("Copy CSV"));
    if (ui::Button("Copy CSV")) copy_csv(window, a, qsim::sweep_csv(a.sweep, a.sweep_qubit));
    const auto origin = ui::GetCursorScreenPos();
    const float w = ui::GetContentRegionAvail().x - 44;
    const float h = std::max(80.f, ui::GetContentRegionAvail().y - 40);
    auto* dl = ui::GetWindowDrawList();
    auto xy = [&](float t, float p) { return ImVec2{origin.x + 32 + w * t, origin.y + 13 + h * (1 - p)}; };
    for (int i = 0; i <= 4; ++i) {
        const float t = i * .25f;
        dl->AddLine(xy(t, 0), xy(t, 1), theme::line);
        dl->AddLine(xy(0, t), xy(1, t), theme::line);
        const auto label = angle_text((i - 2) * std::numbers::pi);
        dl->AddText({xy(t, 0).x - ui::CalcTextSize(label.c_str()).x / 2, xy(t, 0).y + 5}, muted, label.c_str());
    }
    dl->AddText({origin.x, origin.y + 5}, muted, "1.0");
    dl->AddText({origin.x, origin.y + h + 5}, muted, "0.0");
    if (std::abs(selected->param1) <= tau) {
        const float t = (static_cast<float>(selected->param1) / tau + 1) * .5f;
        dl->AddLine(xy(t, 0), xy(t, 1), muted, 1);
    }
    const int last = static_cast<int>(a.sweep.size()) - 1;
    for (int i = 1; i <= last; ++i) {
        const ImVec2 from = xy(float(i - 1) / last, static_cast<float>(a.sweep[i - 1].probability_one));
        const ImVec2 to = xy(float(i) / last, static_cast<float>(a.sweep[i].probability_one));
        const ImU32 c = theme::phase(static_cast<float>(a.sweep[i].angle));
        area(dl, from, to, xy(0, 0).y, theme::fade(c, 34));
        dl->AddLine(from, to, c, 2.5f);
    }
    ui::InvisibleButton("curve", {-1, h + 38});
    const bool hover = ui::IsItemHovered();
    const int idx =
        hover ? std::clamp(int(std::round((ui::GetMousePos().x - origin.x - 32) * last / w)), 0, last) : 0;
    const auto point = a.sweep[idx];
    const bool apply = ui::IsItemClicked();
    if (hover) {
        theme::marker(dl, xy(float(idx) / last, static_cast<float>(point.probability_one)), 5);
        ui::SetTooltip("%.2f rad  gives  %.1f%%\nClick to use it", point.angle, point.probability_one * 100);
    }
    if (apply) {
        selected->param1 = point.angle;
        selected->formula[0].clear();
        a.commit_edit();
        a.seek(a.simulator.total_steps());
    }
}

void timeline(AppState& a, int last) {
    float progress = static_cast<float>(a.simulator.current_step());
    const float t = ease(EaseTimeline, last ? progress / last : 0, last ? progress / last : 0);
    for (int c : {ImGuiCol_FrameBg, ImGuiCol_FrameBgHovered, ImGuiCol_FrameBgActive, ImGuiCol_SliderGrab,
                  ImGuiCol_SliderGrabActive, ImGuiCol_Border})
        ui::PushStyleColor(c, IM_COL32_BLACK_TRANS);
    ui::PushStyleVar(ImGuiStyleVar_GrabMinSize, 14);
    ui::SetNextItemWidth(-64);
    if (ui::SliderFloat("##timeline", &progress, 0, float(last), "", ImGuiSliderFlags_NoInput))
        a.seek(static_cast<int>(std::round(progress)));
    ui::PopStyleVar();
    ui::PopStyleColor(6);
    const ImVec2 lo = ui::GetItemRectMin(), hi = ui::GetItemRectMax();
    const float x0 = lo.x + 9, x1 = hi.x - 9, x = x0 + (x1 - x0) * t, y = (lo.y + hi.y) / 2;
    auto* dl = ui::GetWindowDrawList();
    dl->AddLine({x0, y}, {x1, y}, gray(58), 2);
    dl->AddLine({x0, y}, {x, y}, ink, 2);
    dl->AddCircleFilled({x, y}, ui::IsItemHovered() || ui::IsItemActive() ? 7 : 5.5f, ink);
}

void setup_menu(AppState& a) {
    if (ui::Button("Setup")) ui::OpenPopup("setup");
    ui::SetNextWindowPos({ui::GetItemRectMax().x, ui::GetItemRectMax().y + 4}, ImGuiCond_Always, {1, 0});
    if (!ui::BeginPopup("setup")) return;
    caption("Start state");
    const char* initial[] = {"All zero", "All one", "q0 in a mix of both"};
    ui::SetNextItemWidth(210);
    if (combo("##initial", initial[static_cast<int>(a.initial_state)])) {
        for (int i = 0; i < IM_ARRAYSIZE(initial); ++i)
            if (ui::Selectable(initial[i], i == static_cast<int>(a.initial_state))) {
                a.initial_state = static_cast<qsim::InitialStatePreset>(i);
                a.sync_simulator();
            }
        ui::EndCombo();
    }
    ui::Dummy({0, 2});
    ui::PushStyleVar(ImGuiStyleVar_FramePadding, {3, 3});
    if (ui::Checkbox("Run after every edit", &a.auto_run_on_edit) && a.auto_run_on_edit)
        a.seek(a.simulator.total_steps());
    if (ui::Checkbox("Collapse on measure", &a.collapse_on_measure)) a.sync_simulator();
    tip("Each measurement picks one outcome at random");
    caption("Gate error");
    float error = static_cast<float>(a.gate_error * 100);
    ui::SetNextItemWidth(210);
    if (ui::SliderFloat("##error", &error, 0, 20, error < .05f ? "off" : "%.1f%%", ImGuiSliderFlags_AlwaysClamp)) {
        a.gate_error = error / 100;
        a.sync_simulator();
    }
    tip("After each gate, each qubit it touched can get a random error");
    ui::Checkbox("Show amplitudes", &a.settings.show_amplitudes);
    if (ui::Checkbox("Repeatable samples", &a.fixed_seed)) a.shot_histogram.clear();
    tip("The same seed gives the same counts");
    ui::PopStyleVar();
    if (a.fixed_seed) {
        ui::SetNextItemWidth(80);
        if (ui::InputInt("Seed", &a.seed, 0)) a.shot_histogram.clear();
    }
    ui::EndPopup();
}

void circuit_panel(AppState& a, float spacing) {
    const int n = a.circuit.num_qubits;
    const auto count = std::to_string(n) + " qubits";
    const float key = ui::GetFrameHeight();
    const float controls = 2 * key + ui::CalcTextSize(count.c_str()).x + 16 + 18 + button_width("Setup") +
                           button_width("Undo") + button_width("Redo") + 12;
    const ImVec2 at = ui::GetCursorScreenPos();
    const bool guided = a.guide_stage >= 0;
    const float full = ui::GetContentRegionAvail().x, room = guided ? full : full - controls - 16;
    char stats[64];
    std::snprintf(stats, sizeof(stats), "%d gates, depth %d%s", a.circuit.gate_count(), a.circuit.depth(),
                  a.initial_state == qsim::InitialStatePreset::AllZero ? "" : ", custom start");
    ui::PushFont(heading);
    const float title = std::min(room, ui::CalcTextSize(a.circuit_name.c_str()).x);
    ui::PushClipRect(at, {at.x + room, at.y + 30}, true);
    ui::TextUnformatted(a.circuit_name.c_str());
    ui::PopClipRect();
    ui::PopFont();
    if (!a.circuit_description.empty() && ui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
        ui::BeginTooltip();
        ui::PushTextWrapPos(320);
        ui::TextUnformatted(a.circuit_description.c_str());
        ui::PopTextWrapPos();
        ui::EndTooltip();
    }
    if (title + 16 + ui::CalcTextSize(stats).x < room)
        ui::GetWindowDrawList()->AddText({at.x + title + 16, at.y + 5}, muted, stats);

    if (guided) {
        // The guide has its own Back and Next, so editing and playback step aside.
        ui::SetCursorScreenPos({at.x, at.y + ui::GetFrameHeight() + 5});
        circuit_grid(a, ui::GetContentRegionAvail().y, spacing);
        return;
    }
    ui::SetCursorScreenPos({at.x + full - controls, at.y - 2});
    ui::PushStyleVar(ImGuiStyleVar_FramePadding, {0, ui::GetStyle().FramePadding.y});
    ui::BeginDisabled(n <= 2);
    if (ui::Button("-##qubits", {key, 0})) a.set_num_qubits(n - 1);
    ui::EndDisabled();
    ui::SameLine(0, 8);
    ui::TextUnformatted(count.c_str());
    ui::SameLine(0, 8);
    ui::BeginDisabled(n >= qsim::kMaxQubits);
    if (ui::Button("+##qubits", {key, 0})) a.set_num_qubits(n + 1);
    ui::EndDisabled();
    ui::PopStyleVar();
    ui::SameLine(0, 18);
    setup_menu(a);
    ui::SameLine(0, 6);
    ui::BeginDisabled(!a.simulator.can_undo());
    if (ui::Button("Undo")) a.undo();
    ui::EndDisabled();
    ui::SameLine(0, 6);
    ui::BeginDisabled(!a.simulator.can_redo());
    if (ui::Button("Redo")) a.redo();
    ui::EndDisabled();

    circuit_grid(a, ui::GetContentRegionAvail().y - 38, spacing);
    const int step = a.simulator.current_step(), last = a.simulator.total_steps();
    if (action("Run", true, {54, 0})) {
        if (a.simulator.at_end()) a.simulator.reset();
        a.seek(last);
    }
    ui::SameLine(0, 6);
    if (ui::Button("Back")) a.seek(step - 1);
    ui::SameLine(0, 6);
    if (ui::Button("Step")) a.seek(step + 1);
    ui::SameLine(0, 6);
    if (ui::Button("Reset")) a.seek(0);
    ui::SameLine(0, 12);
    timeline(a, last);
    ui::SameLine();
    ui::TextDisabled("%d of %d", a.simulator.current_step(), last);
}

void editor(AppState& a, GLFWwindow* window) {
    const bool guided = a.guide_stage >= 0;
    const bool keys = !ui::GetIO().WantTextInput && !ui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup);
    if (keys && guided)
        guide_keys(a);
    else if (keys) {
        if (ui::IsKeyPressed(ImGuiKey_Escape)) {
            a.cancel_placement();
            a.eraser_mode = false;
            a.status_message = a.pending_message();
        }
        if ((ui::GetIO().KeyCtrl || ui::GetIO().KeySuper) && ui::IsKeyPressed(ImGuiKey_Z))
            ui::GetIO().KeyShift ? a.redo() : a.undo();
    }
    const ImVec2 origin = ui::GetCursorScreenPos(), size = ui::GetContentRegionAvail();
    const float column = guided ? guide_width : sidebar;
    const float upper = size.y - wizard_strip;
    if (guided)
        pane("guide", origin, {column, upper}, [&] { draw_guide(a); });
    else
        pane("palette", origin, {column, upper}, [&] { palette(a); });
    hline({origin.x, origin.y + upper}, column);
    ui::SetCursorScreenPos({origin.x + pane_padding.x, origin.y + upper + 1});
    const bool usable = guided || !a.circuit.ordered_gates().empty();
    const char* detail = guided ? "Click to close" : usable ? "Explain this circuit" : "Place a gate first";
    if (wizard("The Wizard guide", detail, usable, guided, {column - 2 * pane_padding.x, wizard_strip - 1}))
        guided ? a.stop_guide() : a.start_guide();
    vline({origin.x + column, origin.y}, size.y);

    ui::SetCursorScreenPos({origin.x + column + 1, origin.y});
    ui::BeginChild("workspace", {size.x - column - 1, size.y});
    const ImVec2 at = ui::GetCursorScreenPos(), room = ui::GetContentRegionAvail();
    // Wires spread out while both halves stay comfortable. The circuit scrolls only when it can't be squeezed.
    const float chrome = guided ? 116 : 142, least = 214;
    const float n = static_cast<float>(a.circuit.num_qubits);
    const float spacing = std::clamp(std::floor((room.y * .54f - chrome) / n), 42.f, 84.f);
    const float top = std::min(chrome + n * spacing, std::max(200.f, room.y - std::max(least, room.y * .36f)));
    const float bottom = room.y - top - 1;
    // The All qubits tab already shows every sphere, so the single one steps aside.
    const bool inspect = room.x >= 730 && a.analysis_tab != 2;
    const float side = std::clamp(room.x * .28f, 214.f, 330.f);
    const float main = inspect ? room.x - side - 1 : room.x;
    const float y = at.y + top + 1;
    pane("circuit", at, {room.x, top}, [&] { circuit_panel(a, spacing); });
    hline({at.x, at.y + top}, room.x);
    pane("results", {at.x, y}, {main, bottom}, [&] {
        if (a.circuit.knobs.empty()) {
            a.analysis_tab = std::min(a.analysis_tab, 2);
            a.analysis_tab = tabs(1, {"State vector", "Angle sweep", "All qubits"}, a.analysis_tab, 28);
        } else
            a.analysis_tab = tabs(1, {"State vector", "Angle sweep", "All qubits", "Parameters"}, a.analysis_tab, 28);
        if (a.analysis_tab == 0) {
            pin_state(a);
            distribution(a, window);
        } else {
            ui::Spacing();
            a.analysis_tab == 1 ? sweep_panel(a, window) : a.analysis_tab == 2 ? all_qubits(a) : draw_knobs(a);
        }
    });
    if (inspect) {
        vline({at.x + main, y}, bottom);
        pane("inspector", {at.x + main + 1, y}, {side, bottom}, [&] { inspector(a); });
    }
    ui::EndChild();
}

// The logo opens the app's menu.
void logo_menu(AppState& a, GLFWwindow* window, ImVec2 pos) {
    const float name = ui::CalcTextSize("QForge").x, high = ui::GetFrameHeight() + 2;
    const ImVec2 at{pos.x + 10, pos.y + (header - high) / 2};
    ui::SetCursorScreenPos(at);
    if (ui::InvisibleButton("QForge menu", {name + 69, high})) ui::OpenPopup("app menu");
    const bool open = ui::IsPopupOpen("app menu");
    const bool hot = open || ui::IsItemHovered() || (ui::IsItemFocused() && ui::GetIO().NavVisible);
    const ImVec2 end = ui::GetItemRectMax();
    auto* dl = ui::GetWindowDrawList();
    if (hot) dl->AddRectFilled(at, end, gray(open ? 38 : 26), 4);
    const float y = pos.y + header / 2;
    draw_logo(dl, {pos.x + 31, y}, 26, ink);
    dl->AddText({pos.x + 51, y - ui::GetFontSize() / 2}, ink, "QForge");
    const float x = pos.x + 51 + name + 14;
    const ImVec2 chevron[] = {{x - 4, y - 1.5f}, {x, y + 2.5f}, {x + 4, y - 1.5f}};
    dl->AddPolyline(chevron, 3, hot ? ink : muted, 0, 1.5f);

    ui::SetNextWindowPos({at.x, end.y + 5}, ImGuiCond_Always);
    ui::SetNextWindowSizeConstraints({200, 0}, {FLT_MAX, FLT_MAX});
    if (!ui::BeginPopup("app menu")) return;
    ui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {8, 12});
    draw_app_menu(a, window);
    ui::PopStyleVar();
    ui::EndPopup();
}

// Messages appear at the foot of the sidebar for a moment, clear of every control. Steps of a multi-qubit gate stay until it is placed.
void toast(AppState& a, ImVec2 at, ImVec2 size) {
    static std::string message;
    static double until = 0;
    const double now = ui::GetTime();
    // Opening or closing the guide drops whatever was said before.
    static bool guided = false;
    const bool was = std::exchange(guided, a.guide_stage >= 0);
    if (was != guided) until = 0;
    if (!a.status_message.empty()) {
        message = std::exchange(a.status_message, {});
        until = now + 2.5 + .03 * static_cast<double>(message.size());
    }
    const bool placing = a.current_tab == AppTab::CircuitEditor && a.pending_qubit;
    const std::string shown = placing ? a.pending_message() : message;
    const float alpha = placing ? 1 : std::clamp(static_cast<float>(until - now) * 4, 0.f, 1.f);
    if (alpha <= 0 || shown.empty()) return;
    constexpr float width = sidebar - 24, wrap = width - 24;
    const ImVec2 text = ui::CalcTextSize(shown.c_str(), nullptr, false, wrap);
    // Clear of the wizard and the guide's buttons.
    const float lift = a.current_tab == AppTab::Code ? 52 : a.current_tab != AppTab::CircuitEditor ? 0 : a.guide_stage >= 0 ? wizard_strip + 58 : wizard_strip;
    const ImVec2 lo{at.x + 12, at.y + size.y - text.y - 32 - lift};
    auto* dl = ui::GetForegroundDrawList();
    const int solid = static_cast<int>(255 * alpha);
    dl->AddRectFilled(lo, {lo.x + width, lo.y + text.y + 20}, theme::fade(ink, solid), 4);
    dl->AddText(ui::GetFont(), ui::GetFontSize(), {lo.x + 12, lo.y + 10}, theme::fade(paper, solid), shown.c_str(),
                nullptr, wrap);
}
}  // namespace

void setup_workbench() {
    load_fonts();
    auto& style = ui::GetStyle();
    style.WindowPadding = {14, 12};
    style.FramePadding = {10, 5};
    style.ItemSpacing = {8, 7};
    style.CellPadding = {5, 5};
    style.WindowBorderSize = 1;
    style.FrameBorderSize = 1;
    style.ScrollbarSize = 8;
    style.FrameRounding = 3;
    style.ChildRounding = 0;
    style.WindowRounding = 4;
    style.PopupRounding = 4;
    style.GrabRounding = 2;
    style.GrabMinSize = 5;
    set_theme(false);
}

void set_theme(bool light) {
    theme::set_light(light);
    light ? ui::StyleColorsLight() : ui::StyleColorsDark();
    auto* c = ui::GetStyle().Colors;
    for (int i = 0; i < ImGuiCol_COUNT; ++i) {
        const float v = .3f * c[i].x + .59f * c[i].y + .11f * c[i].z;
        c[i] = {v, v, v, c[i].w};
    }
    c[ImGuiCol_WindowBg] = c[ImGuiCol_MenuBarBg] = color(paper);
    c[ImGuiCol_ChildBg] = c[ImGuiCol_ScrollbarBg] = c[ImGuiCol_TableHeaderBg] = {0, 0, 0, 0};
    c[ImGuiCol_PopupBg] = color(theme::light ? paper : gray(12));
    c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgActive] = color(theme::fill);
    c[ImGuiCol_ModalWindowDimBg] = {0, 0, 0, theme::light ? .3f : .6f};
    c[ImGuiCol_Text] = color(theme::text);
    c[ImGuiCol_TextDisabled] = color(muted);
    c[ImGuiCol_Border] = color(gray(52));
    c[ImGuiCol_Separator] = c[ImGuiCol_TableBorderLight] = c[ImGuiCol_TableBorderStrong] = color(theme::line);
    c[ImGuiCol_TableRowBgAlt] = color(theme::fade(ink, 8));
    c[ImGuiCol_FrameBg] = c[ImGuiCol_Button] = {0, 0, 0, 0};
    c[ImGuiCol_FrameBgHovered] = c[ImGuiCol_FrameBgActive] = color(theme::fill);
    c[ImGuiCol_Header] = color(gray(30));
    c[ImGuiCol_ButtonHovered] = c[ImGuiCol_HeaderHovered] = color(gray(38));
    c[ImGuiCol_ButtonActive] = c[ImGuiCol_HeaderActive] = color(gray(56));
    c[ImGuiCol_CheckMark] = c[ImGuiCol_NavHighlight] = color(ink);
    c[ImGuiCol_SliderGrab] = color(gray(120));
    c[ImGuiCol_SliderGrabActive] = color(gray(140));
    c[ImGuiCol_ScrollbarGrab] = color(gray(48));
    set_window_appearance(light);
}

bool workbench_animating() { return easing; }

void draw_workbench(AppState& a, GLFWwindow* window) {
    easing = false;
    const ImVec2 pos = ui::GetCursorScreenPos(), size = ui::GetContentRegionAvail();
    auto* dl = ui::GetWindowDrawList();
    hline({pos.x, pos.y + header}, size.x);
    logo_menu(a, window, pos);
    ui::SetCursorScreenPos({pos.x + sidebar + 1 + pane_padding.x, pos.y});
    a.current_tab = static_cast<AppTab>(
        tabs(0, {"Circuit", "Code", "VQE", "QAOA MaxCut"}, static_cast<int>(a.current_tab), header));
    const float examples = button_width("Examples"), fresh = button_width("New");
    const float corner = ui::GetFrameHeight() + 6 + account_button_width(a);
    ui::SetCursorScreenPos({pos.x + size.x - pane_padding.x - examples - fresh - 6 - corner, pos.y + 9});
    if (ui::Button("New")) a.replace_circuit({}, "Untitled");
    ui::SameLine(0, 6);
    if (ui::Button("Examples")) a.show_preset_browser = true;
    ui::SameLine(0, 6);
    if (theme_button()) a.settings.light_mode = !a.settings.light_mode;
    account_button(a);

    const ImVec2 body{pos.x, pos.y + header + 1};
    const ImVec2 room{size.x, size.y - header - 1};
    ui::SetCursorScreenPos(body);
    ui::BeginChild("content", room);
    // Arrow keys step through the guide, so they must not also move the keyboard focus.
    auto& flags = ui::GetIO().ConfigFlags;
    const bool arrows = a.guide_stage >= 0 && a.current_tab == AppTab::CircuitEditor && !a.show_preset_browser;
    flags = arrows ? flags & ~ImGuiConfigFlags_NavEnableKeyboard : flags | ImGuiConfigFlags_NavEnableKeyboard;
    if (a.current_tab == AppTab::CircuitEditor)
        editor(a, window);
    else if (a.current_tab == AppTab::Code)
        draw_code(a);
    else if (a.current_tab == AppTab::VQEStudio)
        draw_vqe_studio(a);
    else
        draw_qaoa_studio(a);
    ui::EndChild();
    toast(a, pos, size);
}
