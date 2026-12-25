#include "vqe_view.hpp"
#include "app.hpp"
#include "widgets.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace ui = ImGui;

namespace {

std::string number(const char* format, double value) {
    char out[48];
    std::snprintf(out, sizeof(out), format, value);
    return out;
}

std::string parameter_name(int i) { return kit::theta() + std::to_string(i + 1); }

bool slider(const char* label, double& value, float lo, float hi, const char* format) {
    float v = static_cast<float>(value);
    ui::SetNextItemWidth(-62);
    if (!ui::SliderFloat(label, &v, lo, hi, format, ImGuiSliderFlags_AlwaysClamp)) return false;
    value = v;
    return true;
}

void problem(AppState& app) {
    kit::caption("Hamiltonian");
    const char* names[] = {"XX + ZZ", "H2 molecule", "Transverse Ising", "Heisenberg XXZ", "Custom"};
    for (int i = 0; i < IM_ARRAYSIZE(names); ++i)
        if (kit::choice(names[i], static_cast<int>(app.vqe_h_preset) == i)) {
            app.vqe_h_preset = static_cast<VQEHamiltonianPreset>(i);
            app.sync_vqe_hamiltonian();
        }
    bool changed = false;
    switch (app.vqe_h_preset) {
        case VQEHamiltonianPreset::H2_Molecule:
            changed = slider("Bond", app.vqe_h2_distance, .2f, 2.5f, "%.3f Å");
            break;
        case VQEHamiltonianPreset::TransverseIsing:
        case VQEHamiltonianPreset::HeisenbergXXZ:
            ui::SetNextItemWidth(-62);
            changed = ui::SliderInt("Qubits", &app.vqe_num_qubits, 2, 6, "%d", ImGuiSliderFlags_AlwaysClamp);
            changed |= slider("J", app.vqe_ising_j, .1f, 3, "%.2f");
            break;
        case VQEHamiltonianPreset::Custom:
            ui::SetNextItemWidth(-1);
            changed = ui::InputText("##pauli", app.vqe_custom_h_buf.data(), app.vqe_custom_h_buf.size());
            break;
        default:
            break;
    }
    if (changed) app.sync_vqe_hamiltonian();
    if (app.vqe_h_preset == VQEHamiltonianPreset::Custom && !app.vqe_input_error.empty())
        ui::TextWrapped("Keeping the previous one. %s", app.vqe_input_error.c_str());
    kit::tip(app.vqe_experiment->hamiltonian().to_string().c_str());
}

void ansatz(AppState& app) {
    kit::caption("Ansatz");
    const char* names[] = {"Ry + CNOT", "Hardware efficient", "My circuit"};
    for (int i = 0; i < IM_ARRAYSIZE(names); ++i) {
        const bool usable =
            i == 0 ? app.vqe_num_qubits == 2
                   : i == 1 || (app.circuit.num_qubits == app.vqe_num_qubits &&
                                qsim::CustomCircuitAnsatz(app.circuit).num_params() > 0);
        if (kit::choice(names[i], static_cast<int>(app.vqe_ansatz_preset) == i, usable)) {
            app.vqe_ansatz_preset = static_cast<VQEAnsatzPreset>(i);
            app.sync_vqe_ansatz();
            app.reset_vqe_session();
        }
        if (!usable && ui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ui::SetTooltip("Needs a rotation gate and the same number of qubits");
    }
    if (app.vqe_ansatz_preset != VQEAnsatzPreset::HardwareEfficient) return;
    ui::SetNextItemWidth(-62);
    if (ui::SliderInt("Layers", &app.vqe_hea_layers, 1, 4, "%d", ImGuiSliderFlags_AlwaysClamp)) {
        app.sync_vqe_ansatz();
        app.reset_vqe_session();
    }
}

void optimizer(AppState& app) {
    kit::caption("Optimizer");
    const char* names[] = {"Adam", "Gradient descent", "Nelder-Mead", "SPSA"};
    for (int i = 0; i < IM_ARRAYSIZE(names); ++i)
        if (kit::choice(names[i], static_cast<int>(app.vqe_opt_config.kind) == i)) {
            app.vqe_opt_config.kind = static_cast<qsim::OptimizerKind>(i);
            app.vqe_session->set_config(app.vqe_opt_config);
        }
    ui::Dummy({0, 1});
    if (slider("Rate", app.vqe_opt_config.learning_rate, .005f, .3f, "%.3f"))
        app.vqe_session->set_config(app.vqe_opt_config);
    bool shots = ui::Checkbox("Shot noise", &app.vqe_shot_mode);
    if (app.vqe_shot_mode) {
        ui::SetNextItemWidth(-62);
        shots |= ui::SliderInt("Shots", &app.vqe_shots, 256, 8192, "%d", ImGuiSliderFlags_AlwaysClamp);
    }
    if (shots) app.vqe_experiment->set_shots(app.vqe_shot_mode ? app.vqe_shots : 0);
}

void head(AppState& app) {
    auto& session = *app.vqe_session;
    ui::PushFont(kit::heading);
    ui::TextUnformatted("Ground state");
    ui::PopFont();
    ui::SameLine(0, 14);
    ui::SetCursorPosY(ui::GetCursorPosY() + 5);
    kit::caption(session.is_converged() ? "Converged" : app.vqe_auto_running ? "Running" : "");
    const char* run = app.vqe_auto_running ? "Pause" : "Run";
    kit::corner(64 + kit::button_width("Step") + kit::button_width("Reset") +
                    kit::button_width("Open circuit") + 18,
                kit::heading->FontSize);
    if (kit::action(run, true, {64, 0})) app.vqe_auto_running = !app.vqe_auto_running;
    ui::SameLine(0, 6);
    if (ui::Button("Step")) session.step();
    ui::SameLine(0, 6);
    if (ui::Button("Reset")) app.reset_vqe_session();
    ui::SameLine(0, 6);
    if (ui::Button("Open circuit")) app.push_vqe_to_editor();
    kit::tip("Open the best circuit in the editor");
    ui::Dummy({0, 2});
    kit::metrics({{"Best energy", number("%.4f", app.vqe_session->best_cost())},
                  {"Off by", number("%.4f", std::abs(app.vqe_session->best_cost() - app.vqe_reference))},
                  {"Iteration", std::to_string(app.vqe_session->current_iteration())}});
}

void landscape(AppState& app) {
    const int count = static_cast<int>(app.vqe_session->current_params().size());
    kit::title("Landscape");
    if (count > 2) {
        auto pick = [&](const char* id, int& axis, int other) {
            ui::SetNextItemWidth(68);
            if (!kit::combo(id, parameter_name(axis).c_str())) return;
            for (int i = 0; i < count; ++i)
                if (i != other && ui::Selectable(parameter_name(i).c_str(), i == axis)) {
                    axis = i;
                    app.update_vqe_landscape();
                }
            ui::EndCombo();
        };
        kit::corner(68 * 2 + 6, ui::GetFontSize());
        pick("##x", app.vqe_landscape_px, app.vqe_landscape_py);
        kit::tip("Horizontal parameter");
        ui::SameLine(0, 6);
        pick("##y", app.vqe_landscape_py, app.vqe_landscape_px);
        kit::tip("Vertical parameter");
    }
    const int px = app.vqe_landscape_px, py = app.vqe_landscape_py;
    // Controlled rotations in a custom circuit have a longer period, so only wrap the built-in ansatzes.
    kit::heatmap(app.vqe_landscape, {parameter_name(px), 0, kit::tau, px}, {parameter_name(py), 0, kit::tau, py},
                 app.vqe_session->history(), app.vqe_ansatz_preset != VQEAnsatzPreset::ActiveCircuit, "Energy",
                 ui::GetContentRegionAvail());
}

void parameters(AppState& app) {
    kit::title("Parameters");
    const auto& params = app.vqe_session->current_params();
    ui::BeginChild("list");
    auto* dl = ui::GetWindowDrawList();
    ui::PushFont(kit::mono);
    constexpr float gap = 36, line = 28;
    const float full = ui::GetContentRegionAvail().x;
    const int columns = full >= 560 ? 2 : 1, count = static_cast<int>(params.size());
    const float w = (full - gap * static_cast<float>(columns - 1)) / static_cast<float>(columns);
    const ImVec2 origin = ui::GetCursorScreenPos();
    for (int i = 0; i < count; ++i) {
        const ImVec2 at{origin.x + static_cast<float>(i % columns) * (w + gap),
                        origin.y + static_cast<float>(i / columns) * line};
        const float mid = at.y + 12;
        const float angle = static_cast<float>(params[i]);
        const float turn = angle / kit::tau - std::floor(angle / kit::tau);
        const float x0 = at.x + 40, x1 = at.x + w - 76, x = x0 + (x1 - x0) * turn;
        const ImU32 c = theme::phase(angle);
        dl->AddText({at.x, at.y + 4}, theme::muted, parameter_name(i).c_str());
        dl->AddRectFilled({x0, mid - 2}, {x1, mid + 2}, theme::gray(34));
        dl->AddRectFilled({x0, mid - 2}, {x, mid + 2}, c);
        theme::marker(dl, {x, mid}, 4, c);
        const auto value = number("%+.3f", params[i]);
        dl->AddText({at.x + w - ui::CalcTextSize(value.c_str()).x, at.y + 4}, theme::text, value.c_str());
    }
    ui::Dummy({full, line * static_cast<float>((count + columns - 1) / columns)});
    ui::PopFont();
    ui::EndChild();
}

void history(AppState& app) {
    const auto& steps = app.vqe_session->history();
    if (!ui::BeginTable("history", 4, ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerH)) return;
    ui::TableSetupScrollFreeze(0, 1);
    ui::TableSetupColumn("Step", ImGuiTableColumnFlags_WidthFixed, 44);
    ui::TableSetupColumn("Energy");
    ui::TableSetupColumn("Change");
    ui::TableSetupColumn("Gradient");
    ui::PushStyleColor(ImGuiCol_Text, theme::muted);
    ui::TableHeadersRow();
    ui::PopStyleColor();
    ui::PushFont(kit::mono);
    ImGuiListClipper clip;
    clip.Begin(static_cast<int>(steps.size()));
    while (clip.Step())
        for (int row = clip.DisplayStart; row < clip.DisplayEnd; ++row) {
            const auto& step = steps[steps.size() - 1 - row];
            ui::TableNextRow();
            ui::TableNextColumn();
            ui::TextDisabled("%d", step.iteration);
            ui::TableNextColumn();
            ui::Text("%+.5f", step.cost);
            ui::TableNextColumn();
            ui::Text("%+.5f", step.delta_cost);
            ui::TableNextColumn();
            ui::Text("%.5f", step.grad_norm);
        }
    ui::PopFont();
    ui::EndTable();
}

// One panel for the run: the curve, or the same steps as numbers.
void energy(AppState& app) {
    static bool numbers = false;
    kit::title("Energy");
    const char* other = numbers ? "Chart" : "Table";
    kit::corner(kit::button_width(other), ui::GetFontSize());
    if (ui::Button(other)) numbers = !numbers;
    if (numbers)
        history(app);
    else
        kit::convergence(app.vqe_session->history(), 1, app.vqe_reference, "Exact", kit::range(app.vqe_landscape),
                         ui::GetContentRegionAvail());
}

}  // namespace

void AppState::init_vqe() {
    vqe_opt_config.kind = qsim::OptimizerKind::Adam;
    vqe_opt_config.learning_rate = 0.08;
    vqe_opt_config.max_iterations = 100;
    vqe_opt_config.use_parameter_shift = true;
    sync_vqe_hamiltonian();
}

void AppState::sync_vqe_hamiltonian() {
    qsim::Hamiltonian h(vqe_num_qubits);
    switch (vqe_h_preset) {
        case VQEHamiltonianPreset::XX_ZZ:
            vqe_num_qubits = 2;
            h = qsim::Hamiltonian::two_qubit_xx_zz();
            break;
        case VQEHamiltonianPreset::H2_Molecule:
            vqe_num_qubits = 2;
            h = qsim::Hamiltonian::h2_molecule(vqe_h2_distance);
            break;
        case VQEHamiltonianPreset::TransverseIsing:
            vqe_num_qubits = std::clamp(vqe_num_qubits, 2, 6);
            h = qsim::Hamiltonian::transverse_ising(vqe_num_qubits, vqe_ising_j, vqe_ising_g);
            break;
        case VQEHamiltonianPreset::HeisenbergXXZ:
            vqe_num_qubits = std::clamp(vqe_num_qubits, 2, 6);
            h = qsim::Hamiltonian::heisenberg_xxz(vqe_num_qubits, vqe_ising_j, 1.0);
            break;
        case VQEHamiltonianPreset::Custom:
            try {
                h = qsim::Hamiltonian::from_string(vqe_custom_h_buf.data(), vqe_num_qubits);
                vqe_input_error.clear();
            } catch (const std::exception& ex) {
                vqe_input_error = ex.what();
                return;
            }
            break;
    }

    if ((vqe_ansatz_preset == VQEAnsatzPreset::TwoQubitMinimal && vqe_num_qubits != 2) ||
        (vqe_ansatz_preset == VQEAnsatzPreset::ActiveCircuit && circuit.num_qubits != vqe_num_qubits))
        vqe_ansatz_preset = VQEAnsatzPreset::HardwareEfficient;
    sync_vqe_ansatz();
    if (vqe_experiment) {
        vqe_experiment->set_hamiltonian(std::move(h));
        vqe_experiment->set_shots(vqe_shot_mode ? vqe_shots : 0);
    }
    reset_vqe_session();
}

void AppState::sync_vqe_ansatz() {
    std::shared_ptr<qsim::Ansatz> ansatz;
    switch (vqe_ansatz_preset) {
        case VQEAnsatzPreset::TwoQubitMinimal:
            ansatz = std::make_shared<qsim::TwoQubitRyCnotAnsatz>(true);
            break;
        case VQEAnsatzPreset::HardwareEfficient:
            ansatz = std::make_shared<qsim::HardwareEfficientAnsatz>(vqe_num_qubits, vqe_hea_layers);
            break;
        case VQEAnsatzPreset::ActiveCircuit:
            ansatz = std::make_shared<qsim::CustomCircuitAnsatz>(circuit);
            break;
    }

    if (!vqe_experiment) {
        qsim::Hamiltonian h = qsim::Hamiltonian::two_qubit_xx_zz();
        vqe_experiment = std::make_unique<qsim::VQEExperiment>(std::move(h), ansatz);
    } else {
        vqe_experiment->set_ansatz(ansatz);
    }
}

void AppState::reset_vqe_session() {
    if (!vqe_experiment) return;
    vqe_experiment->set_shots(vqe_shot_mode ? vqe_shots : 0);
    vqe_session = vqe_experiment->create_session(vqe_opt_config);
    vqe_reference = vqe_experiment->hamiltonian().ground_state_energy_exact();
    vqe_auto_running = false;
    vqe_landscape_dirty = true;
    update_vqe_landscape();
}

void AppState::update_vqe_landscape() {
    if (!vqe_experiment || !vqe_session) return;
    const auto& params = vqe_session->current_params();
    if (params.size() < 2) {
        vqe_landscape.clear();
        return;
    }
    if (std::max(vqe_landscape_px, vqe_landscape_py) >= static_cast<int>(params.size())) {
        vqe_landscape_px = 0;
        vqe_landscape_py = 1;
    }
    vqe_landscape = vqe_experiment->compute_2d_landscape(vqe_landscape_px, vqe_landscape_py, 25,
                                                        0.0, 6.2831853, 0.0, 6.2831853, params);
    vqe_landscape_dirty = false;
}

void AppState::push_vqe_to_editor() {
    if (!vqe_experiment || !vqe_session) return;
    const auto& ansatz = vqe_experiment->ansatz();
    if (!ansatz) return;
    replace_circuit(ansatz->build_circuit(vqe_session->best_params()), "Optimized VQE");
    current_tab = AppTab::CircuitEditor;
    status_message = "Opened the best VQE circuit.";
}

void draw_vqe_studio(AppState& app) {
    if (!app.vqe_experiment || !app.vqe_session) app.init_vqe();
    const float rows = std::ceil(static_cast<float>(app.vqe_session->current_params().size()) / 2);
    kit::studio("vqe", {.setup =
                            [&] {
                                kit::caption("How this works");
                                ui::PushTextWrapPos(0);
                                ui::TextWrapped("Looks for the lowest energy. Turn the angles until the curve meets the Exact line.");
                                ui::PopTextWrapPos();
                                kit::divide();
                                problem(app);
                                kit::divide();
                                ansatz(app);
                                kit::divide();
                                optimizer(app);
                            },
                        .head = [&] { head(app); },
                        .views = {[&] { energy(app); }, [&] { landscape(app); }, [&] { parameters(app); }},
                        .strip = 62 + 28 * std::min(5.f, rows)});
}
