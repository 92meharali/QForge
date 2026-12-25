#pragma once

#include "qsim/circuit.hpp"
#include "qsim/code_io.hpp"

#include <atomic>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

// Runs Qiskit or PennyLane code with the Python on this computer and reads the circuit it builds.
// The code has the same access as any other Python program, so it only ever starts from a button.
namespace runner {
enum class Phase { Looking, Running, Installing };

struct Job {
    qsim::Framework framework{};
    bool install = false;
    std::atomic<Phase> phase{Phase::Looking};
    std::atomic<bool> stop{false};
    std::atomic<bool> done{false};
    // Read these only once done is set.
    qsim::Circuit circuit;
    std::string note;     // which circuit was picked when the code has several
    std::string version;  // such as "Qiskit 2.2.3"
    std::string output;   // what the code printed
    std::string error;    // empty when it worked
    int line = 0;         // where it failed, 0 when unknown
    bool missing = false;  // the library isn't installed
    std::vector<std::string> packages;  // what to install when the code needs something else, such as matplotlib
};

const char* library(qsim::Framework framework);

// `python` is the interpreter to use. When empty, the first one that has the library is used.
// `home` holds QForge's own Python environment, which only exists after an install.
std::shared_ptr<Job> run(const std::string& code, qsim::Framework framework, const std::string& python,
                         const std::filesystem::path& home);

// Downloads the library, and more packages if given, into QForge's own environment and leaves every other Python alone.
std::shared_ptr<Job> install(qsim::Framework framework, const std::filesystem::path& home,
                             const std::vector<std::string>& packages = {});
}  // namespace runner
