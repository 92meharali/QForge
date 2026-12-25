#include "gate_art.hpp"
#include "widgets.hpp"

#include <algorithm>
#include <cfloat>
#include <string>

namespace ui = ImGui;
using Gate = qsim::GateKind;
using theme::gray;
using theme::ink;
using theme::muted;
using theme::paper;

namespace {
enum class Look { Solid, Gray, Outline };

Look look(Gate k) {
    const auto& info = qsim::gate_info(k);
    if (info.num_qubits > 1 || info.is_parametric || k == Gate::Measure || k == Gate::Barrier)
        return Look::Outline;
    if (k == Gate::S || k == Gate::T || k == Gate::Sdg || k == Gate::Tdg) return Look::Gray;
    return Look::Solid;
}

void centered(ImDrawList* dl, ImVec2 mid, float size, ImU32 c, const char* str) {
    // Larger text comes from the larger font so it stays sharp.
    ImFont* font = size > 18 ? kit::heading : ui::GetFont();
    const ImVec2 s = font->CalcTextSizeA(size, 1000, 0, str);
    dl->AddText(font, size, {mid.x - s.x / 2, mid.y - s.y / 2}, c, str);
}

// A double line from every measured qubit the gate depends on. The dot is filled when that qubit must give 1.
void condition(ImDrawList* dl, const qsim::CircuitOp& op, int low, int high, float x, const art::Wires& wires, ImU32 on) {
    const float u = wires.scale, half = 2 * u;
    for (int q = 0; op.if_mask >> q; ++q) {
        if (!(op.if_mask >> q & 1)) continue;
        const float from = wires.y(q), to = wires.y(q < low ? low : high);
        for (float side : {-half, half}) dl->AddLine({x + side, from}, {x + side, to}, on, std::max(1.f, 1.2f * u));
        dl->AddCircleFilled({x, from}, 5.5f * u, op.if_ones >> q & 1 ? on : paper);
        dl->AddCircle({x, from}, 5.5f * u, on, 24, std::max(1.f, 1.5f * u));
    }
}

void block(ImDrawList* dl, const std::string& name, const qsim::Step& step, float x, float room, const art::Wires& wires, ImU32 on) {
    int mask = 0;
    bool shared = true;
    for (const auto& op : step.ops) {
        for (int q : qsim::gate_wires(op)) mask |= 1 << q;
        shared = shared && op.if_mask == step.ops[0].if_mask && op.if_ones == step.ops[0].if_ones;
    }
    int low = 0, high = 0;
    while (!(mask >> low & 1)) ++low;
    for (int q = low; mask >> q; ++q) high = q;
    if (shared) condition(dl, step.ops[0], low, high, x, wires, on);
    const float u = wires.scale, w = std::max(20 * u, std::min(room / 2 - 3, 48 * u));
    const ImVec2 lo{x - w, wires.y(low) - 16 * u}, hi{x + w, wires.y(high) + 16 * u};
    dl->AddRectFilled(lo, hi, gray(24), 3);
    dl->AddRect(lo, hi, on, 3, 0, std::max(1.f, 1.5f * u));
    for (int q = low; q <= high; ++q)
        if (!(mask >> q & 1)) dl->AddLine({lo.x, wires.y(q)}, {hi.x, wires.y(q)}, theme::dim, 1);
    const float size = std::min(15.f, ui::GetFontSize() * u), wrap = 2 * w - 8;
    if (size < 7) return;
    const ImVec2 text = ui::GetFont()->CalcTextSizeA(size, FLT_MAX, wrap, name.c_str());
    const ImVec4 clip{lo.x + 2, lo.y + 1, hi.x - 2, hi.y - 1};
    dl->AddText(ui::GetFont(), size, {x - text.x / 2, std::max(lo.y + 2, (lo.y + hi.y - text.y) / 2)}, on, name.c_str(), nullptr, wrap, &clip);
}
}  // namespace

namespace art {
const char* label(Gate kind) {
    switch (kind) {
        case Gate::Sdg:
            return kit::symbol(0x2020, "S\xE2\x80\xA0", "S+");
        case Gate::Tdg:
            return kit::symbol(0x2020, "T\xE2\x80\xA0", "T+");
        case Gate::SWAP:
            return "SWAP";
        default:
            return qsim::gate_info(kind).symbol;
    }
}

void gate(ImDrawList* dl, const qsim::CircuitOp& op, float x, const Wires& wires, ImU32 on) {
    const bool ghost = on != ink;
    const auto k = op.kind;
    const auto& info = qsim::gate_info(k);
    const float u = wires.scale, thin = std::max(1.f, 1.5f * u);
    auto y = [&](int q) { return wires.y(q); };
    if (op.if_mask) {
        const auto on_wires = qsim::gate_wires(op);
        const auto [low, high] = std::minmax_element(on_wires.begin(), on_wires.end());
        condition(dl, op, *low, *high, x, wires, on);
    }
    int target = op.qubit;
    if (info.num_qubits >= 2) {
        target = op.qubit2;
        dl->AddLine({x, y(op.qubit)}, {x, y(target)}, on, thin);
        if (k == Gate::SWAP) {
            const float r = 7 * u;
            for (int q : {op.qubit, target}) {
                dl->AddLine({x - r, y(q) - r}, {x + r, y(q) + r}, on, 2 * u);
                dl->AddLine({x - r, y(q) + r}, {x + r, y(q) - r}, on, 2 * u);
            }
            return;
        }
        dl->AddCircleFilled({x, y(op.qubit)}, 5 * u, on);
        if (k == Gate::CCX) {
            target = op.qubit3;
            dl->AddLine({x, y(op.qubit2)}, {x, y(target)}, on, thin);
            dl->AddCircleFilled({x, y(op.qubit2)}, 5 * u, on);
        }
        if (k == Gate::CNOT || k == Gate::CCX) {
            const float r = 13 * u;
            dl->AddCircleFilled({x, y(target)}, r, paper);
            dl->AddCircle({x, y(target)}, r, on, 40, thin);
            dl->AddLine({x - r, y(target)}, {x + r, y(target)}, on, thin);
            dl->AddLine({x, y(target) - r}, {x, y(target) + r}, on, thin);
            return;
        }
    }
    const float cy = y(target);
    if (k == Gate::Barrier) {
        dl->AddRectFilled({x - 6 * u, cy - 4}, {x + 6 * u, cy + 4}, paper);
        for (float side : {-3 * u, 3 * u})
            dl->AddLine({x + side, cy - 18 * u}, {x + side, cy + 18 * u}, ghost ? on : muted, thin);
        return;
    }
    const Look style = ghost ? Look::Outline : look(k);
    const float pop = ghost || wires.still ? 1 : kit::ease(kit::EaseGate + op.id, 1, .5f);
    const ImVec2 lo{x - 17 * u * pop, cy - 15 * u * pop}, hi{x + 17 * u * pop, cy + 15 * u * pop};
    const float round = 3 * std::min(u, 1.f);
    dl->AddRectFilled(lo, hi, style == Look::Solid ? ink : style == Look::Gray ? gray(74) : paper, round);
    if (style == Look::Outline) dl->AddRect(lo, hi, on, round, 0, thin);
    // Controlled rotations show only the rotation, since the control has its own dot.
    if (const float size = ui::GetFontSize() * u; pop > .75f && size >= 8)
        centered(dl, {x, cy}, size, style == Look::Solid ? paper : on, label(k) + (info.num_qubits == 2 ? 1 : 0));
    if (info.is_parametric && k != Gate::U && !ghost && u >= .8f) {
        // Sits on the side away from the control wire.
        const bool above = info.num_qubits == 2 && op.qubit > target;
        centered(dl, {x, cy + (above ? -1.f : 1.f) * (15 * u + 8)}, 13, muted, kit::angle_text(op.param1).c_str());
    }
}

void gates(ImDrawList* dl, const qsim::Circuit& circuit, const std::function<float(int)>& column, float room, const Wires& wires,
           const std::function<ImU32(const qsim::CircuitOp&)>& shade) {
    for (int b = 0; b < static_cast<int>(circuit.blocks.size()); ++b) {
        int depth = 0;
        bool shown = circuit.blocks[b].open;
        for (int up = circuit.blocks[b].parent; up >= 0; up = circuit.blocks[up].parent, ++depth) shown = shown && circuit.blocks[up].open;
        int first = -1, last = -1;
        for (const auto& op : circuit.ops) {
            if (!shown || !circuit.inside(op, b)) continue;
            first = first < 0 ? op.column : std::min(first, op.column);
            last = std::max(last, op.column);
        }
        if (first < 0) continue;
        const auto [low, high] = circuit.block_span(b);
        const float inset = 2 + 3 * static_cast<float>(depth), tall = std::max(16.f, 23 * wires.scale - 3 * static_cast<float>(depth));
        const ImVec2 lo{column(first) - room / 2 + inset, wires.y(low) - tall}, hi{column(last) + room / 2 - inset, wires.y(high) + tall};
        dl->AddRectFilled(lo, hi, theme::fade(ink, 12), 4);
        dl->AddRect(lo, hi, gray(100), 4);
        if (wires.scale >= .8f) {
            const auto& name = circuit.blocks[b].name;
            const ImVec4 clip{lo.x, lo.y - 14, hi.x, lo.y + 14};
            dl->AddText(ui::GetFont(), 12, {lo.x + 5, lo.y + (depth ? 0.f : -1.f)}, muted, name.c_str(), nullptr, 0, &clip);
        }
    }
    auto color = [&](const qsim::CircuitOp& op) { return shade ? shade(op) : ink; };
    for (const auto& op : circuit.ops)
        if (op.kind == Gate::Barrier) gate(dl, op, column(op.column), wires, color(op));
    for (const auto& step : circuit.steps()) {
        if (step.block >= 0)
            block(dl, circuit.blocks[step.block].name, step, column(step.column), room, wires, color(step.ops[0]));
        else
            gate(dl, step.ops[0], column(step.column), wires, color(step.ops[0]));
    }
}

void circuit(ImDrawList* dl, const qsim::Circuit& circuit, ImVec2 at, ImVec2 size) {
    const int n = circuit.num_qubits, cols = std::max(1, circuit.num_columns());
    const float dx = std::min(size.x / static_cast<float>(cols), 38.f);
    const float dy = std::min(size.y / static_cast<float>(n), 34.f);
    const Wires wires{at.y + (size.y - dy * static_cast<float>(n - 1)) / 2, dy, std::min(dx / 40, dy / 36), true};
    const float left = at.x + (size.x - dx * static_cast<float>(cols)) / 2;
    for (int q = 0; q < n; ++q) dl->AddLine({at.x, wires.y(q)}, {at.x + size.x, wires.y(q)}, theme::dim, 1);
    gates(dl, circuit, [&](int c) { return left + (static_cast<float>(c) + .5f) * dx; }, dx, wires);
}
}  // namespace art
