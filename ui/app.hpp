#pragma once

#include "qsim/ansatz.hpp"
#include "qsim/analysis.hpp"
#include "qsim/circuit.hpp"
#include "qsim/formula.hpp"
#include "qsim/gates.hpp"
#include "qsim/json_io.hpp"
#include "qsim/optimizer.hpp"
#include "qsim/pauli.hpp"
#include "qsim/qaoa.hpp"
#include "qsim/simulator.hpp"
#include "qsim/vqe.hpp"
#include "code_view.hpp"
#include "profiles.hpp"
#include "util.hpp"
#include "writer.hpp"

#include <GLFW/glfw3.h>

#include <array>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

struct PresetEntry {
    std::string path;
    std::string name;
    std::string title;
    std::string description;
    std::string category;
    bool user_preset = false;
    qsim::Circuit circuit;
};

enum class ImportDialog { None, Json, Qasm };

enum class AppTab {
    CircuitEditor,
    Code,
    VQEStudio,
    QAOAStudio,
};

enum class VQEHamiltonianPreset {
    XX_ZZ,
    H2_Molecule,
    TransverseIsing,
    HeisenbergXXZ,
    Custom,
};

enum class VQEAnsatzPreset {
    TwoQubitMinimal,
    HardwareEfficient,
    ActiveCircuit,
};

enum class QAOAGraphPreset {
    Triangle,
    Cycle4,
    Bowtie5,
    Regular6,
    Custom,
};

struct AppState {
    AppTab current_tab = AppTab::CircuitEditor;

    qsim::Circuit circuit;
    qsim::Simulator simulator{2};
    qsim::GateKind selected_gate = qsim::GateKind::H;
    bool eraser_mode = false;
    double rotation_param = 1.5707963267948966;

    bool auto_run_on_edit = true;
    bool collapse_on_measure = false;
    double gate_error = 0;
    qsim::InitialStatePreset initial_state = qsim::InitialStatePreset::AllZero;
    int shot_count = 1024;
    int min_time_columns = 8;
    int seed = 42;
    bool fixed_seed = true;
    int inspected_qubit = 0;
    int analysis_tab = 0;
    int sweep_gate_id = -1;
    int sweep_qubit = 0;
    std::vector<qsim::SweepPoint> sweep;
    std::optional<qsim::StateVector> reference;
    bool reference_mixed = false;
    std::string circuit_name = "Untitled";
    double phi = 0, lambda = 0;
    bool show_gate_help = false;

    void cancel_placement();
    void load_example(const std::string& stem);
    void replace_circuit(qsim::Circuit next, const std::string& name, const std::string& description = {},
                         bool undoable = false);
    void commit_edit();  // puts the last circuit back when a condition would no longer work
    void set_block(int block, bool open);
    void move_knob(int knob, double value);        // while a slider moves
    void keep_knobs(const qsim::Circuit& before);  // when it is let go, so one Undo takes back the whole move
    void seek(int step);

    std::vector<std::pair<int, int>> shot_histogram;

    // The step-by-step guide, see guide.hpp
    int guide_stage = -1;  // -1 when closed
    qsim::Guide guide;          // came with the open file
    std::string guide_circuit;  // the circuit it was written for
    qsim::Guide guide_text;     // on screen now
    bool guide_written = false;  // false falls back to general explanations
    bool guide_ai = false;       // written by Gemini
    std::shared_ptr<writer::Job> guide_job;
    std::string guide_error;
    bool show_guide_key = false;
    qsim::InitialStatePreset guide_initial = qsim::InitialStatePreset::AllZero;
    bool guide_collapse = false;
    double guide_noise = 0;
    void start_guide();
    void write_guide();
    void check_guide();
    void guide_to(int stage);
    void leave_guide();
    void stop_guide();

    CodeState code;

    std::optional<int> pending_qubit;
    std::optional<int> pending_qubit2;
    std::optional<int> pending_column;
    qsim::GateKind pending_gate = qsim::GateKind::CNOT;

    int next_op_id = 1;
    std::string status_message;
    std::string circuit_description;
    std::string current_file_path;
    std::string presets_dir;

    AppSettings settings;
    Profiles profiles;

    bool show_about = false;
    bool show_preset_browser = false;
    bool show_save_preset = false;
    bool show_account = false;
    bool show_my_circuits = false;
    ImportDialog import_dialog = ImportDialog::None;

    std::array<char, 512> import_path_buf{};
    std::array<char, 128> save_preset_name_buf{};
    std::array<char, 256> save_preset_desc_buf{};

    // VQE Studio State
    VQEHamiltonianPreset vqe_h_preset = VQEHamiltonianPreset::XX_ZZ;
    VQEAnsatzPreset vqe_ansatz_preset = VQEAnsatzPreset::TwoQubitMinimal;
    int vqe_num_qubits = 2;
    double vqe_reference = 0;
    std::string vqe_input_error;
    double vqe_h2_distance = 0.7414;
    double vqe_ising_j = 1.0;
    double vqe_ising_g = 0.5;
    std::array<char, 256> vqe_custom_h_buf{"1.0*X0*X1 + 1.0*Z0*Z1"};
    int vqe_hea_layers = 1;
    bool vqe_shot_mode = false;
    int vqe_shots = 1024;
    qsim::OptimizerConfig vqe_opt_config;
    std::unique_ptr<qsim::VQEExperiment> vqe_experiment;
    std::unique_ptr<qsim::OptimizerSession> vqe_session;
    bool vqe_auto_running = false;
    int vqe_steps_per_frame = 1;
    std::vector<std::vector<double>> vqe_landscape;
    bool vqe_landscape_dirty = true;
    int vqe_landscape_px = 0;
    int vqe_landscape_py = 1;

    // QAOA MaxCut Studio State
    QAOAGraphPreset qaoa_graph_preset = QAOAGraphPreset::Cycle4;
    qsim::MaxCutGraph qaoa_graph{4};
    int qaoa_layers = 1;
    bool qaoa_shot_mode = false;
    int qaoa_shots = 1024;
    qsim::OptimizerConfig qaoa_opt_config;
    std::unique_ptr<qsim::QAOAExperiment> qaoa_experiment;
    std::unique_ptr<qsim::OptimizerSession> qaoa_session;
    bool qaoa_auto_running = false;
    int qaoa_steps_per_frame = 1;
    std::vector<std::vector<double>> qaoa_landscape;
    bool qaoa_landscape_dirty = true;
    void sync_simulator();
    int place_gate(int qubit, int column);
    void erase_at(int qubit, int column);
    bool try_load_circuit_file(const std::string& path);
    bool try_import_qasm(const std::string& path);
    void undo();
    void redo();
    void set_num_qubits(int n);
    void export_json(const std::string& path);
    void export_qasm(const std::string& path);
    bool export_circuit_png(const std::string& path);
    void copy_qasm_to_clipboard(struct GLFWwindow* window);
    void save_user_preset(const std::string& name, const std::string& description);
    std::vector<PresetEntry> list_all_presets() const;
    int time_columns() const;
    std::string pending_message() const;
    void apply_settings();
    void persist_settings(int window_w, int window_h);
    void run_shots();

    // VQE Studio Methods
    void init_vqe();
    void sync_vqe_hamiltonian();
    void sync_vqe_ansatz();
    void reset_vqe_session();
    void push_vqe_to_editor();
    void update_vqe_landscape();

    // QAOA Studio Methods
    void init_qaoa();
    void sync_qaoa_graph();
    void reset_qaoa_session();
    void push_qaoa_to_editor();
    void update_qaoa_landscape();
};

std::filesystem::path user_preset_path(const std::string& name);

void app_init(AppState& app, const std::string& presets_dir);
void app_shutdown(AppState& app, int window_w, int window_h);
void app_frame(AppState& app, struct GLFWwindow* window);
void draw_app_menu(AppState& app, struct GLFWwindow* window);  // the items behind the logo
int run_app(int argc, char** argv);
