#include "app.hpp"
#include "util.hpp"
#include "workbench.hpp"
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#include <GLFW/glfw3.h>

#include "qsim/qasm_io.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace {

bool column_has_gate(const qsim::Circuit& circuit, int column, std::initializer_list<int> qubits) {
    for (int q : qubits) {
        if (circuit.op_at(q, column)) return true;
    }
    return false;
}

const char* preset_label(const std::string& stem) {
    if (stem == "entangled_trio") return "Entangled trio";
    if (stem == "interference") return "Interference";
    if (stem == "bell_phi_plus") return "Bell |Phi+>";
    if (stem == "superposition") return "Superposition";
    if (stem == "phase_kick") return "Phase kick";
    if (stem == "swap_test") return "SWAP test";
    if (stem == "entangle_y") return "Entangle + Y";
    if (stem == "ghz_3") return "GHZ (3q)";
    if (stem == "teleportation") return "Teleportation";
    if (stem == "deutsch_jozsa") return "Deutsch-Jozsa";
    if (stem == "qft_3") return "QFT (3q)";
    if (stem == "grover_2") return "Grover |11>";
    if (stem == "bernstein_vazirani") return "Bernstein-Vazirani";
    if (stem == "superdense_coding") return "Superdense coding";
    if (stem == "vqc_demo") return "VQC demo";
    if (stem == "vqe_xx_zz") return "VQE (XX+ZZ)";
    if (stem == "vqe_h2_molecule") return "VQE (H2 Molecule)";
    if (stem == "vqe_ising_model") return "VQE (Ising Model)";
    if (stem == "qaoa_maxcut_triangle") return "QAOA (Triangle)";
    if (stem == "qaoa_maxcut_4cycle") return "QAOA (4-Cycle)";
    return stem.c_str();
}

const char* initial_state_label(qsim::InitialStatePreset preset) {
    switch (preset) {
        case qsim::InitialStatePreset::AllZero:
            return "|0...0>";
        case qsim::InitialStatePreset::AllOne:
            return "|1...1>";
        case qsim::InitialStatePreset::Q0Plus:
            return "|+0...0>";
    }
    return "|0...0>";
}

void draw_gate_cheat_sheet(const AppState& app) {
    if (ImGui::CollapsingHeader("Gate cheat sheet", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6, 4));
        if (ImGui::BeginTable(
                "##cheat", 3,
                ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchSame)) {
            ImGui::TableSetupColumn("Gate", ImGuiTableColumnFlags_WidthFixed, 52.0f);
            ImGui::TableSetupColumn("Matrix / action");
            ImGui::TableSetupColumn("Plain language");
            ImGui::TableHeadersRow();

            const qsim::GateKind gates[] = {
                qsim::GateKind::H,       qsim::GateKind::X,       qsim::GateKind::Y,   qsim::GateKind::Z,
                qsim::GateKind::S,       qsim::GateKind::T,       qsim::GateKind::Sdg, qsim::GateKind::Tdg,
                qsim::GateKind::Rx,      qsim::GateKind::Ry,      qsim::GateKind::Rz,  qsim::GateKind::CNOT,
                qsim::GateKind::CZ,      qsim::GateKind::SWAP,    qsim::GateKind::CCX, qsim::GateKind::U,
                qsim::GateKind::CRx,     qsim::GateKind::CRy,     qsim::GateKind::CRz, qsim::GateKind::I,
                qsim::GateKind::Barrier, qsim::GateKind::Measure,
            };

            for (const auto kind : gates) {
                const auto& info = qsim::gate_info(kind);
                double p1 = 0.0;
                double p2 = 0.0;
                double p3 = 0.0;
                if (info.is_parametric && app.selected_gate == kind) {
                    p1 = app.rotation_param;
                    p2 = app.phi;
                    p3 = app.lambda;
                } else if (kind == qsim::GateKind::Rx || kind == qsim::GateKind::Ry ||
                           kind == qsim::GateKind::Rz) {
                    p1 = 1.5707963267948966;
                }

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::Text("%s", info.symbol);
                ImGui::TableSetColumnIndex(1);
                ImGui::TextWrapped("%s", qsim::gate_matrix_display(kind, p1, p2, p3).c_str());
                ImGui::TableSetColumnIndex(2);
                ImGui::TextWrapped("%s", info.tooltip);
            }
            ImGui::EndTable();
        }
        ImGui::PopStyleVar();
    }
}

void draw_about_modal(AppState& app) {
    if (app.show_about) ImGui::OpenPopup("About QForge");
    ImGui::SetNextWindowSize(ImVec2(510, 390), ImGuiCond_Appearing);
    if (ImGui::BeginPopupModal("About QForge", &app.show_about, ImGuiWindowFlags_AlwaysAutoResize)) {
        const ImVec2 logo_center = {ImGui::GetCursorScreenPos().x + 28.0f,
                                    ImGui::GetCursorScreenPos().y + 28.0f};
        draw_phi_logo(ImGui::GetWindowDrawList(), logo_center, 22.0f, IM_COL32(82, 233, 193, 255), 2.5f);
        ImGui::Dummy(ImVec2(56.0f, 56.0f));
        ImGui::SameLine();
        ImGui::BeginGroup();
        ImGui::TextUnformatted("QForge");
        ImGui::TextDisabled("State-vector quantum simulator");
        ImGui::EndGroup();
        ImGui::Spacing();
        ImGui::TextWrapped(
            "QForge - an educational state-vector simulator.\n\n"
            "Built by Mehar Ali\n"
            "CS @ Information Technology University (ITU)\n"
            "Qiskit Fall Fest organizer | VQC research | QCIT on YouTube\n\n"
            "Conventions: q0 is top wire (MSB). Initial state |0...0>.\n"
            "Engine: C++20 state-vector simulator. UI: Dear ImGui.");
        ImGui::Separator();
        ImGui::TextUnformatted("Links");
        if (ImGui::Button("QCIT on YouTube")) {
            open_external_url("https://www.youtube.com/@QCIT");
        }
        ImGui::SameLine();
        if (ImGui::Button("Portfolio (meharali.dev)")) {
            open_external_url("https://meharali.dev");
        }
        ImGui::Spacing();
        if (ImGui::Button("Close", ImVec2(120, 0))) app.show_about = false;
        ImGui::EndPopup();
    }
}

void draw_preset_browser(AppState& app) {
    static std::vector<PresetEntry> presets;
    static ImGuiTextFilter search;
    if (app.show_preset_browser && !ImGui::IsPopupOpen("Preset Browser")) {
        presets = app.list_all_presets();
        search.Clear();
        ImGui::OpenPopup("Preset Browser");
    }
    ImGui::SetNextWindowSize({728, 490}, ImGuiCond_Appearing);
    if (ImGui::BeginPopupModal("Preset Browser", &app.show_preset_browser)) {
        static int category_filter = 0;
        const char* filters[] = {"All", "Basics", "Algorithms", "Advanced", "Research", "User"};
        ImGui::SetNextItemWidth(150.0f);
        ImGui::Combo("Category", &category_filter, filters, IM_ARRAYSIZE(filters));
        ImGui::SameLine();
        search.Draw("Search", 295);
        if (ImGui::BeginTable(
                "presets", 4,
                ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchSame,
                ImVec2(-1, -42))) {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn("Category", ImGuiTableColumnFlags_WidthFixed, 84);
            ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthFixed, 148);
            ImGui::TableSetupColumn("Description", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("Open", ImGuiTableColumnFlags_WidthFixed, 58);
            ImGui::TableHeadersRow();
            for (const auto& pe : presets) {
                if (category_filter > 0 && pe.category != filters[category_filter]) continue;
                if (!search.PassFilter(
                        (pe.name + " " + preset_label(pe.name) + " " + pe.description).c_str()))
                    continue;
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextUnformatted(pe.category.c_str());
                ImGui::TableSetColumnIndex(1);
                ImGui::TextWrapped("%s%s", preset_label(pe.name), pe.user_preset ? " (user)" : "");
                ImGui::TableSetColumnIndex(2);
                ImGui::TextWrapped("%s",
                                   pe.description.empty() ? "(no description)" : pe.description.c_str());
                ImGui::TableSetColumnIndex(3);
                ImGui::PushID(pe.path.c_str());
                if (ImGui::Button("Load")) {
                    app.try_load_circuit_file(pe.path);
                    app.show_preset_browser = false;
                }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        if (ImGui::Button("Close", ImVec2(120, 0))) app.show_preset_browser = false;
        ImGui::EndPopup();
    }
}

void draw_save_preset_modal(AppState& app) {
    if (app.show_save_preset) {
        if (app.save_preset_desc_buf[0] == '\0' && !app.circuit_description.empty()) {
            std::snprintf(app.save_preset_desc_buf.data(), app.save_preset_desc_buf.size(), "%s",
                          app.circuit_description.c_str());
        }
        ImGui::OpenPopup("Save User Preset");
    }
    if (ImGui::BeginPopupModal("Save User Preset", &app.show_save_preset,
                               ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::InputText("Name", app.save_preset_name_buf.data(), app.save_preset_name_buf.size());
        ImGui::InputTextMultiline("Description", app.save_preset_desc_buf.data(),
                                  app.save_preset_desc_buf.size(), ImVec2(400, 80));
        ImGui::TextDisabled("Saved to ~/.config/quantum-lab/presets/");
        if (ImGui::Button("Save", ImVec2(100, 0))) {
            app.save_user_preset(app.save_preset_name_buf.data(), app.save_preset_desc_buf.data());
            app.show_save_preset = false;
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(100, 0))) app.show_save_preset = false;
        ImGui::EndPopup();
    }
}

void draw_import_modal(AppState& app) {
    if (app.import_dialog == ImportDialog::None) return;
    const bool qasm = app.import_dialog == ImportDialog::Qasm;
    const char* title = qasm ? "Import OpenQASM Circuit" : "Import JSON Circuit";
    ImGui::OpenPopup(title);
    bool open = true;
    if (ImGui::BeginPopupModal(title, &open, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::SetNextItemWidth(390);
        ImGui::InputText("File path", app.import_path_buf.data(), app.import_path_buf.size());
        if (ImGui::Button("Browse...")) {
            const auto path = qasm ? native_open_qasm_dialog()
                                   : native_open_file_dialog("Import Circuit JSON", "JSON (*.json)|*.json");
            if (path) {
                std::snprintf(app.import_path_buf.data(), app.import_path_buf.size(), "%s", path->c_str());
            }
        }
        if (ImGui::Button("Import", ImVec2(100, 0))) {
            const bool ok = qasm ? app.try_import_qasm(app.import_path_buf.data())
                                 : app.try_load_circuit_file(app.import_path_buf.data());
            if (ok) app.import_dialog = ImportDialog::None;
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(100, 0))) app.import_dialog = ImportDialog::None;
        if (app.import_dialog == ImportDialog::None) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (!open) app.import_dialog = ImportDialog::None;
}

void draw_file_menu(AppState& app, GLFWwindow* window) {
    if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("New circuit")) app.replace_circuit({}, "Untitled");
        if (ImGui::MenuItem("Import JSON...")) app.import_dialog = ImportDialog::Json;
        if (ImGui::MenuItem("Import QASM...")) app.import_dialog = ImportDialog::Qasm;
        if (ImGui::MenuItem("Export JSON...")) {
            if (auto path = native_save_file_dialog("Export Circuit JSON", "circuit_export.json")) {
                app.export_json(*path);
            }
        }
        if (ImGui::MenuItem("Export QASM...")) {
            if (auto path = native_save_qasm_dialog()) app.export_qasm(*path);
        }
        if (ImGui::MenuItem("Export PNG...")) {
            if (auto path = native_save_png_dialog()) app.export_circuit_png(*path);
        }
        if (ImGui::MenuItem("Copy QASM")) app.copy_qasm_to_clipboard(window);
        if (ImGui::MenuItem("Save as Preset...")) app.show_save_preset = true;
        if (ImGui::MenuItem("Preset Browser...")) app.show_preset_browser = true;
        ImGui::Separator();
        if (ImGui::BeginMenu("Recent Files")) {
            if (app.settings.recent_files.empty()) {
                ImGui::MenuItem("(none)", nullptr, false, false);
            } else {
                for (const auto path : std::vector<std::string>(app.settings.recent_files)) {
                    const auto filename = std::filesystem::path(path).filename().string();
                    if (ImGui::MenuItem(filename.c_str())) {
                        if (std::filesystem::path(path).extension() == ".qasm")
                            app.try_import_qasm(path);
                        else
                            app.try_load_circuit_file(path);
                    }
                    if (ImGui::IsItemHovered()) {
                        ImGui::BeginTooltip();
                        ImGui::TextUnformatted(path.c_str());
                        ImGui::EndTooltip();
                    }
                }
            }
            ImGui::EndMenu();
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Help")) {
        if (ImGui::MenuItem("Gate reference")) app.show_gate_help = true;
        if (ImGui::MenuItem("About")) app.show_about = true;
        ImGui::EndMenu();
    }
}

}  // namespace

void app_init(AppState& app, const std::string& presets_dir) {
    setup_workbench();
    app.presets_dir = presets_dir;
    app.settings.load();
    app.apply_settings();
    app.settings.ensure_dirs();
    app.circuit.num_qubits = 2;
    app.simulator = qsim::Simulator(2);
    app.sync_simulator();
    app.init_vqe();
    app.init_qaoa();
    if (std::filesystem::exists(std::filesystem::path(presets_dir) / "entangled_trio.json"))
        app.load_example("entangled_trio");
}

void AppState::apply_settings() {
    filter_probs = settings.filter_probs;
    auto_run_on_edit = settings.auto_run_on_edit;
    collapse_on_measure = settings.collapse_on_measure;
    shot_count = std::clamp(settings.shot_count, 1, 100000);
    settings.shot_count = shot_count;
    const int preset = std::clamp(settings.initial_state, 0, 2);
    initial_state = static_cast<qsim::InitialStatePreset>(preset);
}

void AppState::persist_settings(int window_w, int window_h) {
    settings.filter_probs = filter_probs;
    settings.auto_run_on_edit = auto_run_on_edit;
    settings.collapse_on_measure = collapse_on_measure;
    settings.initial_state = static_cast<int>(initial_state);
    settings.shot_count = shot_count;
    settings.window_width = window_w;
    settings.window_height = window_h;
    settings.save();
}

void app_shutdown(AppState& app, int window_w, int window_h) { app.persist_settings(window_w, window_h); }

int AppState::time_columns() const { return std::max(min_time_columns, circuit.num_columns() + 2); }

std::string AppState::pending_message() const {
    if (eraser_mode) return "ERASE mode - click a cell to remove its gate.";
    if (selected_gate == qsim::GateKind::CCX) {
        if (!pending_qubit.has_value()) return "CCX: click first control qubit.";
        if (!pending_qubit2.has_value()) return "CCX: click second control qubit.";
        return "CCX: click target qubit.";
    }
    const auto& info = qsim::gate_info(selected_gate);
    if (info.num_qubits == 2 && !pending_qubit.has_value()) {
        return std::string(info.name) + ": click control qubit, then target.";
    }
    if (info.num_qubits == 2 && pending_qubit.has_value()) {
        return std::string(info.name) + ": click target qubit.";
    }
    return std::string("Selected ") + info.name + " - click a circuit cell.";
}

void AppState::cancel_placement() {
    pending_qubit.reset();
    pending_qubit2.reset();
    pending_column.reset();
}

void AppState::seek(int step) {
    step = std::clamp(step, 0, simulator.total_steps());
    while (simulator.current_step() > step) simulator.step_back();
    while (simulator.current_step() < step) simulator.step_forward();
    shot_histogram.clear();
    status_message = "Viewing step " + std::to_string(step) + ".";
}

void AppState::commit_edit() {
    simulator.push_history(circuit);
    sync_simulator();
}

void AppState::sync_simulator() {
    cancel_placement();
    sweep.clear();
    inspected_qubit = std::min(inspected_qubit, circuit.num_qubits - 1);
    sweep_qubit = std::min(sweep_qubit, circuit.num_qubits - 1);
    if (reference && reference->num_qubits() != circuit.num_qubits) reference.reset();
    try {
        simulator.set_initial_state(initial_state);
        simulator.set_collapse_on_measure(collapse_on_measure);
        simulator.load_circuit(circuit);
        if (auto_run_on_edit) {
            simulator.run_all();
        }
        shot_histogram.clear();
    } catch (const std::exception& ex) {
        status_message = std::string("Simulation error: ") + ex.what();
    }
}

void AppState::run_shots() {
    shot_histogram =
        fixed_seed ? simulator.sample_shots(shot_count, seed) : simulator.sample_shots(shot_count);
    status_message = "Sampled the displayed state at step " + std::to_string(simulator.current_step()) + ".";
}

void AppState::set_num_qubits(int n) {
    n = std::clamp(n, 2, 12);
    if (n == circuit.num_qubits) return;
    circuit.num_qubits = n;
    circuit.ops.erase(std::remove_if(circuit.ops.begin(), circuit.ops.end(),
                                     [n](const qsim::CircuitOp& op) {
                                         auto spans = [&](int q) { return q >= 0 && q < n; };
                                         if (!spans(op.qubit)) return true;
                                         if (op.qubit2 >= 0 && !spans(op.qubit2)) return true;
                                         if (op.qubit3 >= 0 && !spans(op.qubit3)) return true;
                                         return false;
                                     }),
                      circuit.ops.end());
    commit_edit();
    status_message = "Qubits set to " + std::to_string(n) + ".";
}

void AppState::replace_circuit(qsim::Circuit next, const std::string& name, const std::string& description) {
    if (next.num_qubits < 2 || next.num_qubits > 12)
        throw std::invalid_argument("Editor supports 2 to 12 qubits");
    int id = 1;
    for (auto& op : next.ops) {
        op.id = id++;
        if (op.column < 0 || op.column > 10000 || !std::isfinite(op.param1) || !std::isfinite(op.param2) ||
            !std::isfinite(op.param3))
            throw std::invalid_argument("Invalid circuit column or angle");
        const int n = qsim::gate_info(op.kind).num_qubits;
        auto valid = [&](int q) { return q >= 0 && q < next.num_qubits; };
        if (!valid(op.qubit) || (n >= 2 && (!valid(op.qubit2) || op.qubit == op.qubit2)) ||
            (n == 3 && (!valid(op.qubit3) || op.qubit == op.qubit3 || op.qubit2 == op.qubit3)))
            throw std::invalid_argument("Invalid gate wires");
    }
    next_op_id = id;
    circuit = std::move(next);
    circuit_name = name;
    circuit_description = description;
    current_file_path.clear();
    sweep_gate_id = -1;
    analysis_tab = 0;
    eraser_mode = false;
    current_tab = AppTab::CircuitEditor;
    simulator.clear_history();
    sync_simulator();
    status_message = "Click an empty cell to add a gate. Click a gate to inspect it or right-click to erase.";
}

void AppState::load_example(const std::string& stem) {
    try {
        auto doc = qsim::load_circuit_file((std::filesystem::path(presets_dir) / (stem + ".json")).string());
        replace_circuit(std::move(doc.circuit), preset_label(stem), doc.description);
    } catch (const std::exception& e) {
        status_message = e.what();
    }
}

bool AppState::try_load_circuit_file(const std::string& path) {
    try {
        auto doc = qsim::load_circuit_file(path);
        replace_circuit(std::move(doc.circuit), preset_label(std::filesystem::path(path).stem().string()),
                        doc.description);
        current_file_path = path;
        settings.add_recent_file(path);
        return true;
    } catch (const std::exception& ex) {
        status_message = std::string("Load error: ") + ex.what();
        return false;
    }
}

void AppState::export_json(const std::string& path) {
    const std::string out_path = path.empty() ? "circuit_export.json" : path;
    try {
        qsim::save_circuit_file(out_path, circuit, circuit_description);
        current_file_path = out_path;
        settings.add_recent_file(out_path);
        status_message = "Exported to " + out_path;
    } catch (const std::exception& ex) {
        status_message = std::string("Export failed: ") + ex.what();
    }
}

bool AppState::try_import_qasm(const std::string& path) {
    if (path.empty()) {
        status_message = "Import path is empty.";
        return false;
    }
    try {
        replace_circuit(qsim::load_qasm_file(path), std::filesystem::path(path).stem().string());
        current_file_path = path;
        settings.add_recent_file(path);
        return true;
    } catch (const std::exception& ex) {
        status_message = std::string("QASM import error: ") + ex.what();
        return false;
    }
}

void AppState::export_qasm(const std::string& path) {
    const std::string out_path = path.empty() ? "circuit.qasm" : path;
    try {
        const int omitted = qsim::count_unsupported_qasm_gates(circuit);
        qsim::save_qasm_file(out_path, circuit);
        current_file_path = out_path;
        settings.add_recent_file(out_path);
        status_message = "Exported QASM to " + out_path;
        if (omitted > 0) {
            status_message +=
                " (warning: " + std::to_string(omitted) + " gate(s) omitted - use JSON for full fidelity)";
        }
    } catch (const std::exception& ex) {
        status_message = std::string("QASM export failed: ") + ex.what();
    }
}

bool AppState::export_circuit_png(const std::string& path) {
    const std::string out_path = path.empty() ? "circuit.png" : path;
    int w = 0;
    int h = 0;
    if (time_columns() > 1024) {
        status_message = "Circuit too wide to export as PNG. Use JSON or QASM.";
        return false;
    }
    const auto rgba = render_circuit_rgba(circuit, min_time_columns, w, h);
    if (!write_png_file(out_path, w, h, rgba)) {
        status_message = "PNG export failed.";
        return false;
    }
    status_message = "Exported PNG to " + out_path;
    return true;
}

void AppState::copy_qasm_to_clipboard(GLFWwindow* window) {
    if (!window) return;
    const std::string qasm = qsim::circuit_to_qasm(circuit);
    glfwSetClipboardString(window, qasm.c_str());
    const int omitted = qsim::count_unsupported_qasm_gates(circuit);
    status_message = "Copied OpenQASM to clipboard.";
    if (omitted > 0) {
        status_message += " (warning: " + std::to_string(omitted) + " gate(s) omitted)";
    }
}

void AppState::save_user_preset(const std::string& name, const std::string& description) {
    if (name.empty()) {
        status_message = "Preset name required.";
        return;
    }
    std::string safe_name;
    for (char c : name) {
        if (std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-') {
            safe_name += c;
        } else if (c == ' ') {
            safe_name += '_';
        }
    }
    if (safe_name.empty()) safe_name = "preset";

    const auto path = AppSettings::user_presets_dir() / (safe_name + ".json");
    try {
        settings.ensure_dirs();
        qsim::save_circuit_file(path.string(), circuit, description, "User");
        circuit_description = description;
        settings.add_recent_file(path.string());
        status_message = "Saved user preset: " + safe_name;
    } catch (const std::exception& ex) {
        status_message = std::string("Save preset failed: ") + ex.what();
    }
}

std::vector<PresetEntry> AppState::list_all_presets() const {
    namespace fs = std::filesystem;
    std::vector<PresetEntry> entries;

    auto collect = [&](const fs::path& dir, bool user) {
        if (!fs::is_directory(dir)) return;
        for (const auto& entry : fs::directory_iterator(dir)) {
            if (entry.path().extension() != ".json") continue;
            PresetEntry pe;
            pe.path = entry.path().string();
            pe.name = entry.path().stem().string();
            try {
                auto doc = qsim::load_circuit_file(pe.path);
                pe.description = doc.description;
                pe.category = doc.category;
            } catch (const std::exception&) {
                continue;
            }
            if (pe.category.empty()) pe.category = user ? "User" : "Uncategorized";
            pe.user_preset = user;
            entries.push_back(std::move(pe));
        }
    };

    collect(presets_dir, false);
    collect(AppSettings::user_presets_dir(), true);
    std::sort(entries.begin(), entries.end(), [](const PresetEntry& a, const PresetEntry& b) {
        if (a.category != b.category) return a.category < b.category;
        return a.name < b.name;
    });
    return entries;
}

int AppState::place_gate(int qubit, int column) {
    if (eraser_mode) {
        erase_at(qubit, column);
        return -1;
    }

    if (selected_gate == qsim::GateKind::CCX) {
        if (circuit.num_qubits < 3) {
            status_message = "Add a third qubit to place a Toffoli gate.";
            return -1;
        }
        if (!pending_qubit.has_value()) {
            if (column_has_gate(circuit, column, {qubit})) {
                status_message = "Cell already occupied.";
                return -1;
            }
            pending_qubit = qubit;
            pending_column = column;
            pending_gate = qsim::GateKind::CCX;
            status_message = pending_message();
            return -1;
        }
        if (!pending_qubit2.has_value()) {
            const int col = pending_column.value_or(column);
            if (column != col) {
                status_message = "CCX: use the same time column for all three clicks.";
                return -1;
            }
            if (column_has_gate(circuit, col, {qubit})) {
                status_message = "Cell already occupied.";
                return -1;
            }
            if (qubit == *pending_qubit) {
                status_message = "CCX: controls must differ.";
                return -1;
            }
            pending_qubit2 = qubit;
            status_message = pending_message();
            return -1;
        }
        const int col = pending_column.value_or(column);
        if (column != col) {
            status_message = "CCX: use the same time column for all three clicks.";
            return -1;
        }
        const int c1 = *pending_qubit;
        const int c2 = *pending_qubit2;
        if (c1 == c2 || c1 == qubit || c2 == qubit) {
            pending_qubit.reset();
            pending_qubit2.reset();
            pending_column.reset();
            status_message = "CCX: all three qubits must differ.";
            return -1;
        }
        if (column_has_gate(circuit, col, {c1, c2, qubit})) {
            status_message = "Cell already occupied.";
            return -1;
        }
        qsim::CircuitOp op{qsim::GateKind::CCX, col, c1, c2, qubit, 0.0, 0.0, 0.0, next_op_id++};
        pending_qubit.reset();
        pending_qubit2.reset();
        pending_column.reset();
        circuit.add_op(op);
        commit_edit();
        status_message = "Placed CCX.";
        return op.id;
    }

    const auto& info = qsim::gate_info(selected_gate);
    if (info.num_qubits == 2) {
        if (!pending_qubit.has_value()) {
            if (column_has_gate(circuit, column, {qubit})) {
                status_message = "Cell already occupied.";
                return -1;
            }
            pending_qubit = qubit;
            pending_column = column;
            pending_gate = selected_gate;
            status_message = pending_message();
            return -1;
        }
        const int q0 = *pending_qubit;
        const int col = pending_column.value_or(column);
        if (column != col) {
            status_message = "Use the same time column for control and target.";
            return -1;
        }
        const qsim::GateKind gate = pending_gate;
        pending_qubit.reset();
        pending_column.reset();
        if (gate == qsim::GateKind::SWAP && q0 == qubit) {
            status_message = "SWAP: control and target must differ.";
            return -1;
        }
        if (q0 == qubit) {
            status_message = "Control and target must differ.";
            return -1;
        }
        if (column_has_gate(circuit, col, {q0, qubit})) {
            status_message = "Cell already occupied.";
            return -1;
        }
        qsim::CircuitOp op{gate, col, q0, qubit, -1, info.is_parametric ? rotation_param : 0.0, 0.0, 0.0, next_op_id++};
        circuit.add_op(op);
        commit_edit();
        status_message = "Placed " + std::string(qsim::gate_info(gate).name) + ".";
        return op.id;
    }

    if (circuit.op_at(qubit, column)) {
        status_message = "Cell already occupied.";
        return -1;
    }
    qsim::CircuitOp op{selected_gate,
                       column,
                       qubit,
                       -1,
                       -1,
                       info.is_parametric ? rotation_param : 0.0,
                       selected_gate == qsim::GateKind::U ? phi : 0.0,
                       selected_gate == qsim::GateKind::U ? lambda : 0.0,
                       next_op_id++};
    circuit.add_op(op);
    commit_edit();
    status_message = "Placed " + std::string(info.name) + ".";
    return op.id;
}

void AppState::erase_at(int qubit, int column) {
    const auto existing = circuit.op_at(qubit, column);
    if (!existing) return;
    circuit.remove_op(existing->id);
    commit_edit();
    status_message = "Gate erased.";
}

void AppState::undo() {
    qsim::Circuit c = circuit;
    if (simulator.undo(c)) {
        circuit = c;
        sync_simulator();
        status_message = "Undo.";
    }
}

void AppState::redo() {
    qsim::Circuit c = circuit;
    if (simulator.redo(c)) {
        circuit = c;
        sync_simulator();
        status_message = "Redo.";
    }
}

void app_frame(AppState& app, GLFWwindow* window) {
    const auto* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::Begin("##main", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_MenuBar |
                     ImGuiWindowFlags_NoSavedSettings);
    if (ImGui::BeginMenuBar()) {
        draw_file_menu(app, window);
        ImGui::EndMenuBar();
    }
    if (app.vqe_auto_running && app.vqe_session && !app.vqe_session->is_converged()) app.vqe_session->step();
    if (app.qaoa_auto_running && app.qaoa_session && !app.qaoa_session->is_converged())
        app.qaoa_session->step();

    if (app.vqe_session && app.vqe_session->is_converged()) app.vqe_auto_running = false;
    if (app.qaoa_session && app.qaoa_session->is_converged()) app.qaoa_auto_running = false;

    draw_workbench(app, window);
    draw_about_modal(app);
    draw_preset_browser(app);
    draw_save_preset_modal(app);
    draw_import_modal(app);
    if (app.show_gate_help) ImGui::OpenPopup("Gate reference");
    ImGui::SetNextWindowSize({690, 490}, ImGuiCond_Appearing);
    if (ImGui::BeginPopupModal("Gate reference", &app.show_gate_help)) {
        draw_gate_cheat_sheet(app);
        ImGui::EndPopup();
    }
    ImGui::End();
}

static void glfw_error_callback(int error, const char* description) {
    std::cerr << "GLFW Error " << error << ": " << description << '\n';
}

int run_app(int argc, char** argv) {
    if (argc >= 3 && std::strcmp(argv[1], "--write-icon") == 0) {
        const int size = argc > 3 ? std::clamp(std::atoi(argv[3]), 16, 1024) : 128;
        return export_app_icon_png(argv[2], size) ? 0 : 1;
    }

    glfwSetErrorCallback(glfw_error_callback);
    if (const char* use_x11 = std::getenv("QUANTUM_LAB_USE_X11"); use_x11 && use_x11[0] == '1') {
        glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_X11);
    }
#ifdef __APPLE__
    glfwInitHint(GLFW_COCOA_CHDIR_RESOURCES, GLFW_FALSE);
#endif
    if (!glfwInit()) return 1;

    setup_linux_desktop_integration();

    AppSettings settings;
    settings.load();

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif
    int x, y, width, height;
    glfwGetMonitorWorkarea(glfwGetPrimaryMonitor(), &x, &y, &width, &height);
    settings.window_width = std::min(settings.window_width, std::max(760, width - 30));
    settings.window_height = std::min(settings.window_height, std::max(540, height - 50));
    glfwWindowHintString(GLFW_WAYLAND_APP_ID, "quantum-lab");

    GLFWwindow* window =
        glfwCreateWindow(settings.window_width, settings.window_height, "QForge", nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        return 1;
    }
    glfwSetWindowSizeLimits(window, 760, 540, GLFW_DONT_CARE, GLFW_DONT_CARE);
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
#ifndef __APPLE__
    set_window_icon(window);
#endif

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    AppState app;
    app_init(app, resolve_presets_dir(argc, argv));

    while (!glfwWindowShouldClose(window)) {
        if (app.vqe_auto_running || app.qaoa_auto_running || ImGui::IsAnyMouseDown())
            glfwPollEvents();
        else
            glfwWaitEventsTimeout(1.0 / 30.0);
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        app_frame(app, window);

        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(0.753f, 0.753f, 0.753f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
    }

    int w, h;
    glfwGetWindowSize(window, &w, &h);
    app_shutdown(app, w, h);

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}

int main(int argc, char** argv) { return run_app(argc, argv); }
