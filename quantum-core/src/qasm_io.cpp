#include "qsim/qasm_io.hpp"

#include "qsim/gates.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace qsim {

namespace {

constexpr double kPi = 3.14159265358979323846;

std::string trim(std::string s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {
        s.erase(s.begin());
    }
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
        s.pop_back();
    }
    return s;
}

std::string strip_comment(std::string line) {
    const std::size_t pos = line.find("//");
    if (pos != std::string::npos) {
        line = line.substr(0, pos);
    }
    return trim(line);
}

std::string to_lower(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

double parse_angle_token(std::string token) {
    token = trim(token);
    token = to_lower(token);
    if (token.empty()) throw std::invalid_argument("empty angle");

    if (token == "pi") return kPi;
    if (token == "-pi") return -kPi;
    if (token == "pi/2") return kPi / 2.0;
    if (token == "-pi/2") return -kPi / 2.0;
    if (token == "pi/4") return kPi / 4.0;
    if (token == "-pi/4") return -kPi / 4.0;
    if (token == "2*pi" || token == "2pi") return 2.0 * kPi;
    if (token == "-2*pi" || token == "-2pi") return -2.0 * kPi;

    std::size_t idx = 0;
    const double v = std::stod(token, &idx);
    if (!std::isfinite(v) || idx != token.size()) {
        throw std::invalid_argument("invalid angle: " + token);
    }
    return v;
}

double parse_angle_expr(const std::string& expr) {
    std::string inner = trim(expr);
    if (!inner.empty() && inner.front() == '(' && inner.back() == ')') {
        inner = trim(inner.substr(1, inner.size() - 2));
    }
    return parse_angle_token(inner);
}

int parse_qubit_index(const std::string& token) {
    const std::string t = trim(token);
    if (t.size() < 4 || t[0] != 'q' || t[1] != '[' || t.back() != ']') {
        throw std::invalid_argument("expected q[i], got: " + token);
    }
    const auto digits = t.substr(2, t.size() - 3);
    if (digits.find_first_not_of("0123456789") != std::string::npos)
        throw std::invalid_argument("Invalid qubit index");
    return std::stoi(digits);
}

std::vector<std::string> split_args(const std::string& args) {
    std::vector<std::string> parts;
    std::string current;
    int depth = 0;
    for (char c : args) {
        if (c == '(') {
            ++depth;
            current.push_back(c);
        } else if (c == ')') {
            --depth;
            current.push_back(c);
        } else if (c == ',' && depth == 0) {
            parts.push_back(trim(current));
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    if (!args.empty()) parts.push_back(trim(current));
    return parts;
}

struct Instruction {
    GateKind kind;
    const char* name;
};

constexpr Instruction instructions[] = {{GateKind::I, "id"},
                                        {GateKind::H, "h"},
                                        {GateKind::X, "x"},
                                        {GateKind::Y, "y"},
                                        {GateKind::Z, "z"},
                                        {GateKind::S, "s"},
                                        {GateKind::Sdg, "sdg"},
                                        {GateKind::T, "t"},
                                        {GateKind::Tdg, "tdg"},
                                        {GateKind::Rx, "rx"},
                                        {GateKind::Ry, "ry"},
                                        {GateKind::Rz, "rz"},
                                        {GateKind::U, "u3"},
                                        {GateKind::CNOT, "cx"},
                                        {GateKind::CZ, "cz"},
                                        {GateKind::SWAP, "swap"},
                                        {GateKind::CCX, "ccx"},
                                        {GateKind::CRx, "crx"},
                                        {GateKind::CRy, "cry"},
                                        {GateKind::CRz, "crz"},
                                        {GateKind::Barrier, "barrier"},
                                        {GateKind::Measure, "measure"}};

bool valid_wires(const CircuitOp& op, int n) {
    auto valid = [n](int q) { return 0 <= q && q < n; };
    const int arity = gate_info(op.kind).num_qubits;
    return valid(op.qubit) && (arity < 2 || (valid(op.qubit2) && op.qubit2 != op.qubit)) &&
           (arity < 3 || (valid(op.qubit3) && op.qubit3 != op.qubit2 && op.qubit3 != op.qubit));
}

// OpenQASM 2 can only compare whole registers, so circuits with conditions get one register per bit.
void emit_qasm_gate(std::ostringstream& out, const CircuitOp& op, bool split) {
    if (op.if_mask) {
        int q = 0;
        while (!(op.if_mask >> q & 1)) ++q;
        if (op.if_mask != 1 << q)
            throw std::invalid_argument("OpenQASM 2 can't express a gate that depends on two measurements. Use the Code tab.");
        out << "if(c" << q << "==" << (op.if_ones >> q & 1) << ") ";
    }
    const auto& info = gate_info(op.kind);
    for (auto [kind, name] : instructions)
        if (kind == op.kind) out << name;
    if (info.is_parametric) {
        out << '(' << op.param1;
        if (op.kind == GateKind::U) out << ',' << op.param2 << ',' << op.param3;
        out << ')';
    }
    out << " q[" << op.qubit << ']';
    if (info.num_qubits >= 2) out << ",q[" << op.qubit2 << ']';
    if (info.num_qubits >= 3) out << ",q[" << op.qubit3 << ']';
    if (op.kind == GateKind::Measure) split ? out << " -> c" << op.qubit << "[0]" : out << " -> c[" << op.qubit << ']';
    out << ";\n";
}

CircuitOp parse_gate(const std::string& stmt, int column, int n) {
    const auto split = stmt.find_first_of(" (\t\n");
    if (split == std::string::npos) throw std::invalid_argument("Missing operands");
    auto name = to_lower(stmt.substr(0, split));
    if (name == "cnot") name = "cx";
    if (name == "u") name = "u3";
    const auto it = std::find_if(std::begin(instructions), std::end(instructions),
                                 [&](auto cmd) { return cmd.name == name; });
    if (it == std::end(instructions)) throw std::invalid_argument("Unknown gate " + name);
    CircuitOp op{it->kind, column};
    op.id = column + 1;
    const auto& info = gate_info(op.kind);
    std::string rest = trim(stmt.substr(split));
    if (info.is_parametric) {
        const auto end = rest.find(')');
        if (rest.empty() || rest.front() != '(' || end == std::string::npos)
            throw std::invalid_argument("Expected gate parameters");
        auto params = split_args(rest.substr(1, end - 1));
        if (params.size() != (op.kind == GateKind::U ? 3u : 1u))
            throw std::invalid_argument("Wrong number of angles");
        op.param1 = parse_angle_expr(params[0]);
        if (op.kind == GateKind::U) {
            op.param2 = parse_angle_expr(params[1]);
            op.param3 = parse_angle_expr(params[2]);
        }
        rest = trim(rest.substr(end + 1));
    }
    if (op.kind == GateKind::Measure) {
        auto arrow = rest.find("->");
        if (arrow == std::string::npos) throw std::invalid_argument("Expected measure q[i] -> c[i]");
        const int q = parse_qubit_index(rest.substr(0, arrow));
        const auto bit = trim(rest.substr(arrow + 2)), wire = std::to_string(q);
        if (bit != "c[" + wire + "]" && bit != "c" + wire + "[0]")
            throw std::invalid_argument("Only matching classical bit indices are supported");
        rest = rest.substr(0, arrow);
    }
    if (op.kind == GateKind::Barrier && rest == "q") rest = "q[0]";
    const auto args = split_args(rest);
    if (op.kind == GateKind::Barrier) {
        for (const auto& arg : args)
            if (parse_qubit_index(arg) >= n) throw std::invalid_argument("Invalid barrier wire");
    } else if (args.size() != static_cast<std::size_t>(info.num_qubits)) {
        throw std::invalid_argument("Wrong number of wires for " + name);
    }
    if (args.empty()) throw std::invalid_argument("Missing wire");
    op.qubit = parse_qubit_index(args[0]);
    if (info.num_qubits >= 2) op.qubit2 = parse_qubit_index(args[1]);
    if (info.num_qubits == 3) op.qubit3 = parse_qubit_index(args[2]);
    if (!valid_wires(op, n)) throw std::invalid_argument("Invalid wires for " + name);
    return op;
}

}  // namespace

std::string circuit_to_qasm(const Circuit& circuit) {
    std::ostringstream out;
    out << std::setprecision(std::numeric_limits<double>::max_digits10);
    out << "OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[" << circuit.num_qubits << "];\n";
    auto ops = circuit.ops;
    std::stable_sort(ops.begin(), ops.end(), [](const auto& a, const auto& b) {
        return a.column == b.column ? a.id < b.id : a.column < b.column;
    });
    const bool split = std::any_of(ops.begin(), ops.end(), [](const auto& op) { return op.if_mask != 0; });
    if (std::any_of(ops.begin(), ops.end(), [](const auto& op) { return op.kind == GateKind::Measure; }))
        for (int q = 0; q < (split ? circuit.num_qubits : 1); ++q)
            split ? out << "creg c" << q << "[1];\n" : out << "creg c[" << circuit.num_qubits << "];\n";
    for (const auto& op : ops) {
        if (valid_wires(op, circuit.num_qubits)) emit_qasm_gate(out, op, split);
    }
    return out.str();
}

Circuit circuit_from_qasm(const std::string& qasm) {
    Circuit circuit;
    circuit.num_qubits = 0;
    int classical = 0;
    std::istringstream in(qasm);
    std::string line, buffer;
    int line_number = 0;
    try {
        while (std::getline(in, line)) {
            ++line_number;
            buffer += " " + strip_comment(line);
            std::size_t end;
            while ((end = buffer.find(';')) != std::string::npos) {
                auto stmt = trim(buffer.substr(0, end));
                buffer.erase(0, end + 1);
                if (stmt.empty() || to_lower(stmt) == "openqasm 2.0" || stmt == "include \"qelib1.inc\"")
                    continue;
                if (stmt.starts_with("qreg ") || stmt.starts_with("creg ")) {
                    const bool quantum = stmt[0] == 'q';
                    if (const auto name = trim(stmt.substr(5)); !quantum && name.ends_with("[1]") && name.size() > 4 && name[0] == 'c' &&
                        name.find_first_not_of("0123456789", 1) == name.size() - 3) {
                        classical = std::max(classical, std::stoi(name.substr(1)) + 1);  // one register per bit
                        continue;
                    }
                    int& count = quantum ? circuit.num_qubits : classical;
                    auto reg = trim(stmt.substr(5));
                    if (count || reg.empty() || reg.front() != (quantum ? 'q' : 'c'))
                        throw std::invalid_argument("Use a single register q and optional register c");
                    reg[0] = 'q';
                    count = parse_qubit_index(reg);
                    if (count < 1 || count > 20) throw std::invalid_argument("Invalid register size");
                    continue;
                }
                if (!circuit.num_qubits) throw std::invalid_argument("Declare qreg before gates");
                int condition = -1, value = 0;
                if (stmt.starts_with("if")) {
                    const auto open = stmt.find('('), middle = stmt.find("=="), close = stmt.find(')');
                    if (open == std::string::npos || middle == std::string::npos || close == std::string::npos || open > middle || middle > close)
                        throw std::invalid_argument("Expected if(c0==1)");
                    const auto name = trim(stmt.substr(open + 1, middle - open - 1)), number = trim(stmt.substr(middle + 2, close - middle - 2));
                    if (name.size() < 2 || name.size() > 3 || name[0] != 'c' || name.find_first_not_of("0123456789", 1) != std::string::npos ||
                        (number != "0" && number != "1"))
                        throw std::invalid_argument("Conditions need one register per bit, like if(c0==1)");
                    condition = std::stoi(name.substr(1));
                    if (condition >= circuit.num_qubits || condition >= classical) throw std::invalid_argument("Missing classical bit");
                    value = number == "1";
                    stmt = trim(stmt.substr(close + 1));
                }
                auto op = parse_gate(stmt, static_cast<int>(circuit.ops.size()), circuit.num_qubits);
                if (condition >= 0) {
                    op.if_mask = 1 << condition;
                    op.if_ones = value << condition;
                }
                if (op.kind == GateKind::Measure && op.qubit >= classical)
                    throw std::invalid_argument("Missing classical bit");
                circuit.add_op(op);
            }
        }
        if (!trim(buffer).empty()) throw std::invalid_argument("Missing semicolon");
        if (!circuit.num_qubits) throw std::invalid_argument("Missing qreg");
        if (const auto problem = condition_problem(circuit); !problem.empty()) throw std::invalid_argument(problem);
    } catch (const std::exception& e) {
        throw std::invalid_argument("Line " + std::to_string(line_number) + " - " + e.what());
    }
    return circuit;
}

Circuit load_qasm_file(const std::string& path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("failed to open QASM file: " + path);
    std::ostringstream ss;
    ss << file.rdbuf();
    return circuit_from_qasm(ss.str());
}

void save_qasm_file(const std::string& path, const Circuit& circuit) {
    std::ofstream file(path);
    if (!file) throw std::runtime_error("failed to write QASM file: " + path);
    file << circuit_to_qasm(circuit);
}

int count_unsupported_qasm_gates(const Circuit& circuit) {
    return std::count_if(circuit.ops.begin(), circuit.ops.end(),
                         [&](const auto& op) { return !valid_wires(op, circuit.num_qubits); });
}

}  // namespace qsim
