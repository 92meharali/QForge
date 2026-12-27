#pragma once

#include "qsim/circuit.hpp"
#include "qsim/simulator.hpp"

#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace qforge {

struct PauliTerm {
    std::string pauli;  // length = num qubits; q0 is the first char (MSB)
    double coeff = 0.0;
};

struct VqeConfig {
    std::string hamiltonian_name = "h2";
    std::vector<PauliTerm> terms;
    int layers = 2;
    std::string optimizer = "parameter-shift";
    double step_size = 0.25;
};

struct QaoaConfig {
    int qubits = 4;
    int layers = 1;
    std::vector<std::pair<int, int>> edges;
    std::string optimizer = "parameter-shift";
    double step_size = 0.25;
};

struct OptHistory {
    std::vector<double> energies;
    std::vector<std::vector<double>> params;
    double energy = 0.0;
    std::vector<double> best_params;
    std::string message;
};

class Session {
public:
    static constexpr int kMinQubits = 2;
    static constexpr int kMaxQubits = 20;

    Session();

    std::string version() const;

    int num_qubits() const { return circuit_.num_qubits; }
    void set_num_qubits(int n);

    int add_gate(const std::string& kind, int column, int qubit, int qubit2, int qubit3,
                 double param1, double param2, double param3);
    bool remove_gate(int id);
    void clear_circuit();
    void set_gate_params(int id, double param1, double param2, double param3);

    int gate_count() const { return circuit_.gate_count(); }
    int depth() const { return circuit_.depth(); }
    int num_columns() const { return circuit_.num_columns(); }

    bool undo();
    bool redo();

    std::string circuit_json() const;
    void import_circuit_json(const std::string& json);
    std::string gates_catalog_json() const;

    void set_auto_run(bool enabled) { auto_run_ = enabled; }
    bool auto_run() const { return auto_run_; }
    void set_initial_state(const std::string& preset);
    std::string initial_state() const;
    void set_collapse_on_measure(bool collapse);
    bool collapse_on_measure() const { return collapse_on_measure_; }

    void run();
    void step_forward();
    void step_back();
    void reset();
    void set_step(int step);
    int current_step() const { return simulator_.current_step(); }
    int total_steps() const { return simulator_.total_steps(); }
    int highlight_column() const;

    std::string state_json(double threshold = 0.0) const;
    std::string qubit_views_json() const;
    std::string sample_shots_json(int shots);
    std::string sweep_param_json(int op_id, double start, double end, int steps);

    std::string export_json() const;
    void import_json(const std::string& json);
    std::string export_qasm() const;
    void import_qasm(const std::string& qasm);
    int qasm_unsupported_count() const;
    std::string export_code(const std::string& dialect) const;

    void vqe_configure(const std::string& json);
    std::string vqe_run(int max_iters);
    std::string vqe_result_json() const;
    void vqe_open_circuit();

    void qaoa_configure(const std::string& json);
    std::string qaoa_run(int max_iters);
    std::string qaoa_result_json() const;
    void qaoa_open_circuit();

    std::string description() const { return description_; }
    void set_description(const std::string& d) { description_ = d; }

private:
    void commit_edit();
    void sync_simulator(bool run_if_auto = true);
    void assign_ids();
    qsim::Circuit vqe_ansatz(const std::vector<double>& params) const;
    qsim::Circuit qaoa_circuit(const std::vector<double>& params) const;
    double pauli_expectation(const qsim::StateVector& state, const PauliTerm& term) const;
    double hamiltonian_energy(const qsim::StateVector& state,
                              const std::vector<PauliTerm>& terms) const;
    OptHistory optimize_params(std::vector<double> params, int max_iters,
                               const std::string& optimizer, double step_size,
                               const std::function<double(const std::vector<double>&)>& energy_fn);

    qsim::Circuit circuit_;
    qsim::Simulator simulator_;
    int next_op_id_ = 1;
    bool auto_run_ = true;
    bool collapse_on_measure_ = false;
    qsim::InitialStatePreset initial_preset_ = qsim::InitialStatePreset::AllZero;
    std::string description_;
    std::string category_;

    VqeConfig vqe_;
    OptHistory vqe_result_;
    QaoaConfig qaoa_;
    OptHistory qaoa_result_;
};

}  // namespace qforge
