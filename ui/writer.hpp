#pragma once

#include "qsim/json_io.hpp"

#include <atomic>
#include <filesystem>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

// Has Gemini write the guide for a circuit that has none. The simulator supplies the facts, the model only
// explains them, and text with percentages the simulator did not produce is dropped.
namespace writer {
constexpr int max_gates = 60;

struct Problem : std::runtime_error {
    explicit Problem(const std::string& text, bool key = false, bool retry = false)
        : std::runtime_error(text), bad_key(key), try_again(retry) {}
    bool bad_key;    // the key itself was refused
    bool try_again;  // another model or a second attempt may work
};

struct Job {
    std::string circuit;  // as JSON, to match the answer to the circuit on screen
    std::atomic<bool> done{false};
    // Read these only once done is set.
    qsim::Guide guide;
    std::string error;
    bool bad_key = false;
};

// What the simulator says about every gate, in plain text.
std::string facts(const qsim::Circuit& circuit);
std::string request(const qsim::Circuit& circuit, const std::vector<qsim::CircuitDocument>& examples,
                    const std::string& model);
// Throws Problem when the reply is an error or not a usable guide.
qsim::Guide parse(const std::string& reply, const qsim::Circuit& circuit);

// Works in the background and saves the guide in `folder`.
std::shared_ptr<Job> start(const qsim::Circuit& circuit, const std::string& key,
                           std::vector<qsim::CircuitDocument> examples, std::filesystem::path folder);
std::optional<qsim::Guide> load(const std::filesystem::path& folder, const std::string& circuit);
void save(const std::filesystem::path& folder, const std::string& circuit, const qsim::Guide& guide);

// The key sits in its own file that only this user account can read.
bool valid_key(const std::string& key);
std::string load_key(const std::filesystem::path& file);
bool save_key(const std::filesystem::path& file, const std::string& key);
}  // namespace writer
