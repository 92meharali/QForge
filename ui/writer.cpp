#include "writer.hpp"

#include "explain.hpp"
#include "qsim/simulator.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <numbers>
#include <random>
#include <regex>
#include <sstream>
#include <thread>
#include <utility>

#ifndef _WIN32
#include <sys/wait.h>
#endif

#include <nlohmann/json.hpp>

namespace fs = std::filesystem;
using nlohmann::json;

namespace {
const char* const address = "https://generativelanguage.googleapis.com/v1beta/interactions";
// Both are on the free tier. The second steps in when the first is busy or used up.
const char* const models[] = {"gemini-helium", "gemini-4-hydrogen"};

const char* const rules =
    "You write short guides for people who are new to quantum computing. A guide walks through one circuit, one "
    "gate at a time.\n"
    "The facts you get come from an exact simulator that starts with every qubit at 0. Treat them as true. Never "
    "contradict them.\n"
    "intro: one to three sentences on what this circuit does and what to watch for. Name a well-known circuit or "
    "algorithm only if the gates really are that one. If the circuit has no clear purpose, say plainly what it "
    "shows.\n"
    "steps: exactly one text per gate, in the given order. One or two sentences each. Say why the gate is there and "
    "how it connects to the gates around it. The reader already sees the gate's definition and its changes, so do "
    "not repeat those. If a gate changes nothing, say why.\n"
    "result: two or three sentences on what the final counts show and why they come out that way.\n"
    "Use everyday words and short sentences. Explain a term the first time you use it. Write results as plain digits "
    "like 01, where the first digit is q0. Use only percentages that appear in the facts. Use plain keyboard "
    "characters, no markdown, no formulas and no dashes between clauses.";

std::string digits(int index, int qubits) {
    auto label = qsim::basis_label(index, qubits);
    std::erase_if(label, [](char c) { return c != '0' && c != '1'; });
    return label;
}

std::string likely(const qsim::StateVector& state) {
    std::vector<std::pair<double, int>> found;
    for (int i = 0; i < static_cast<int>(state.size()); ++i)
        if (state.probability(i) > 1e-6) found.push_back({state.probability(i), i});
    std::stable_sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    constexpr std::size_t shown = 8;
    std::string out;
    for (std::size_t i = 0; i < std::min(shown, found.size()); ++i) {
        const double turn = std::arg(state.amplitudes()[found[i].second]) * 180 / std::numbers::pi;
        char text[64];
        std::snprintf(text, sizeof(text), "%s%s %.1f%% phase %.0f", i ? ", " : "",
                      digits(found[i].second, state.num_qubits()).c_str(), 100 * found[i].first,
                      turn < -179.5 ? 180 : std::round(turn) + 0.);
        out += text;
    }
    if (found.size() > shown) out += " and " + std::to_string(found.size() - shown) + " more";
    return out;
}

// The interface font covers plain characters only.
std::string plain(const std::string& text) {
    static const std::pair<const char*, const char*> swaps[] = {
        {"\u2018", "'"}, {"\u2019", "'"},   {"\u201c", "\""}, {"\u201d", "\""}, {"\u2013", "-"},
        {"\u2014", ", "}, {"\u2026", "..."}, {"\u00a0", " "},  {"\u2212", "-"}};
    std::string s = text;
    for (const auto& [from, to] : swaps)
        for (std::size_t at = 0; (at = s.find(from, at)) != std::string::npos;) s.replace(at, std::string(from).size(), to);
    std::string out;
    for (unsigned char c : s) {
        if (c == '\n' || c == '\t' || c == '\r') c = ' ';
        if (c < 32 || c > 126 || c == '`' || c == '*') continue;
        if (c == ' ' && (out.empty() || out.back() == ' ')) continue;
        if (c == ',' && !out.empty() && out.back() == ' ') out.pop_back();
        out += static_cast<char>(c);
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

std::vector<double> percentages(const std::string& text) {
    static const std::regex number(R"((\d+(?:\.\d+)?)\s*(?:%|percent))");
    std::vector<double> out;
    for (std::sregex_iterator it(text.begin(), text.end(), number), end; it != end; ++it)
        out.push_back(std::stod((*it)[1]));
    return out;
}

// Rounding is fine, inventing is not.
bool supported(const std::string& text, const std::vector<double>& known) {
    for (double p : percentages(text))
        if (std::none_of(known.begin(), known.end(), [p](double k) { return std::abs(p - k) <= 1.5; })) return false;
    return true;
}

[[noreturn]] void fail(const json& error) {
    const std::string all = error.dump();
    auto has = [&](const char* word) { return all.find(word) != std::string::npos; };
    const int code = error.contains("code") && error["code"].is_number() ? error["code"].get<int>() : 0;
    if (has("API_KEY") || has("API key") || code == 401 || code == 403)
        throw writer::Problem("Google did not accept the key.", true);
    if (code == 429 || has("RESOURCE_EXHAUSTED") || has("rate_limit") || has("quota"))
        throw writer::Problem("The free limit is used up for now. Try again later.", false, true);
    throw writer::Problem("Google's service had a problem. Try again in a moment.", false, true);
}

fs::path file_for(const fs::path& folder, const std::string& circuit) {
    std::uint64_t hash = 14695981039346656037ull;  // FNV-1a, the same on every platform
    for (unsigned char c : circuit) hash = (hash ^ c) * 1099511628211ull;
    char name[32];
    std::snprintf(name, sizeof(name), "%016llx.json", static_cast<unsigned long long>(hash));
    return folder / name;
}

std::string read(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

std::string quoted(const std::string& text) {
    std::string out = "\"";
    for (char c : text) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out + '"';
}

// curl ships with macOS, Windows and nearly every Linux. Its settings go through a pipe, so the key never shows
// up in the list of running programs.
std::string post(const std::string& body, const std::string& key) {
    std::random_device random;
    const auto stem = "qforge-" + std::to_string(random()) + std::to_string(random());
    const fs::path sent = fs::temp_directory_path() / (stem + ".json"), received = fs::temp_directory_path() / (stem + ".out");
    std::ofstream(sent, std::ios::binary) << body;
    std::ostringstream config;
    config << "url = " << quoted(address) << "\nheader = " << quoted("x-goog-api-key: " + key)
           << "\nheader = \"Content-Type: application/json\"\nheader = \"Api-Revision: 2026-05-20\"\ndata-binary = "
           << quoted("@" + sent.string()) << "\noutput = " << quoted(received.string())
           << "\nconnect-timeout = 15\nmax-time = 150\nsilent\n";
#ifdef _WIN32
    FILE* pipe = _popen("curl -q -K -", "w");
#else
    FILE* pipe = popen("curl -q -K - 2>/dev/null", "w");
#endif
    int status = -1;
    if (pipe) {
        const auto text = config.str();
        std::fwrite(text.data(), 1, text.size(), pipe);
#ifdef _WIN32
        status = _pclose(pipe);
#else
        status = pclose(pipe);
        status = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
#endif
    }
    const auto reply = read(received);
    std::error_code ignored;
    fs::remove(sent, ignored);
    fs::remove(received, ignored);
    if (status == 127 || status == 9009) throw writer::Problem("Written guides need curl, which isn't installed.");
    if (status == 28) throw writer::Problem("Google took too long to answer. Try again.", false, true);
    if (status != 0) throw writer::Problem("Couldn't reach Google. Check your internet connection.");
    return reply;
}
}  // namespace

namespace writer {
std::string facts(const qsim::Circuit& circuit) {
    qsim::Simulator sim(circuit.num_qubits);
    sim.load_circuit(circuit);
    const auto steps = circuit.steps();
    std::string out = std::to_string(circuit.num_qubits) + " qubits, " + std::to_string(steps.size()) + " gates.\n";
    int number = 0;
    for (const auto& step : steps) {
        const auto before = sim.state();
        sim.step_forward();
        out += "Gate " + std::to_string(++number) + ": " + explain::title(circuit, step) + ". " + explain::role(circuit, step) + " Changes:";
        for (const auto& line : explain::changes(before, sim.state(), circuit, step)) out += " " + line;
        out += " State: " + likely(sim.state()) + ".\n";
    }
    out += "Chance of reading 1 at the end:";
    for (int q = 0; q < circuit.num_qubits; ++q) {
        char text[32];
        std::snprintf(text, sizeof(text), "%s q%d %.0f%%", q ? "," : "", q,
                      std::abs(100 * (1 - sim.state().prob_qubit_zero(q))));
        out += text;
    }
    return out + ".\n";
}

std::string request(const qsim::Circuit& circuit, const std::vector<qsim::CircuitDocument>& examples,
                    const std::string& model) {
    std::string input;
    for (const auto& doc : examples)
        input += "Example facts:\n" + facts(doc.circuit) + "Example guide:\n" +
                 json{{"intro", doc.guide.intro}, {"steps", doc.guide.steps}, {"result", doc.guide.result}}.dump() + "\n\n";
    const auto count = std::to_string(circuit.steps().size());
    input += "Write the guide for this circuit. It needs exactly " + count + " steps.\n" + facts(circuit);
    const json text{{"type", "string"}};
    return json{{"model", model},
                {"system_instruction", rules},
                {"input", input},
                {"store", false},
                {"generation_config", {{"thinking_level", "medium"}}},
                {"response_format",
                 {{"type", "text"},
                  {"mime_type", "application/json"},
                  {"schema",
                   {{"type", "object"},
                    {"properties",
                     {{"intro", text},
                      {"steps", {{"type", "array"}, {"items", text}, {"description", "Exactly " + count + " texts, one per gate"}}},
                      {"result", text}}},
                    {"required", {"intro", "steps", "result"}}}}}}}
        .dump();
}

qsim::Guide parse(const std::string& reply, const qsim::Circuit& circuit) {
    const Problem unusable("The answer from Google was not usable. Try again.", false, true);
    auto root = json::parse(reply, nullptr, false);
    if (root.is_array() && !root.empty()) root = json(root[0]);
    if (!root.is_object()) throw unusable;
    if (root.contains("error")) fail(root["error"]);
    qsim::Guide guide;
    try {
        std::string text;
        for (const auto& step : root.at("steps"))
            if (step.value("type", "") == "model_output")
                for (const auto& part : step.at("content"))
                    if (part.value("type", "") == "text") text += part.at("text").get<std::string>();
        const auto answer = json::parse(text);
        guide.intro = plain(answer.at("intro").get<std::string>());
        guide.result = plain(answer.at("result").get<std::string>());
        for (const auto& step : answer.at("steps")) guide.steps.push_back(plain(step.get<std::string>()));
    } catch (const json::exception&) {
        throw unusable;
    }
    if (guide.steps.size() != circuit.steps().size()) throw unusable;
    // An empty text falls back to the general one on screen.
    auto known = percentages(facts(circuit));
    known.insert(known.end(), {0, 100});
    auto check = [&](std::string& text) {
        if (text.size() > 700 || !supported(text, known)) text.clear();
    };
    check(guide.intro);
    check(guide.result);
    for (auto& step : guide.steps) check(step);
    if (std::all_of(guide.steps.begin(), guide.steps.end(), [](const auto& s) { return s.empty(); })) throw unusable;
    return guide;
}

std::shared_ptr<Job> start(const qsim::Circuit& circuit, const std::string& key,
                           std::vector<qsim::CircuitDocument> examples, fs::path folder) {
    auto job = std::make_shared<Job>();
    job->circuit = qsim::circuit_to_json(circuit);
    std::thread([job, circuit, key, examples = std::move(examples), folder = std::move(folder)] {
        for (const char* model : models) {
            try {
                job->guide = parse(post(request(circuit, examples, model), key), circuit);
                job->error.clear();
                save(folder, job->circuit, job->guide);
                break;
            } catch (const Problem& problem) {
                job->error = problem.what();
                job->bad_key = problem.bad_key;
                if (!problem.try_again) break;
            } catch (const std::exception&) {
                job->error = "Couldn't write the guide. Try again.";
                break;
            }
        }
        job->done = true;
    }).detach();
    return job;
}

std::optional<qsim::Guide> load(const fs::path& folder, const std::string& circuit) {
    const auto saved = json::parse(read(file_for(folder, circuit)), nullptr, false);
    try {
        if (!saved.is_object() || saved.at("circuit") != circuit) return {};
        return qsim::Guide{saved.at("intro"), saved.at("steps"), saved.at("result")};
    } catch (const json::exception&) {
        return {};
    }
}

void save(const fs::path& folder, const std::string& circuit, const qsim::Guide& guide) {
    std::error_code ignored;
    fs::create_directories(folder, ignored);
    std::ofstream(file_for(folder, circuit), std::ios::binary)
        << json{{"circuit", circuit}, {"intro", guide.intro}, {"steps", guide.steps}, {"result", guide.result}}.dump(2);
}

bool valid_key(const std::string& key) {
    return key.size() >= 20 && key.size() <= 200 && std::all_of(key.begin(), key.end(), [](unsigned char c) {
        return c < 128 && (std::isalnum(c) || c == '-' || c == '_' || c == '.');
    });
}

std::string load_key(const fs::path& file) {
    const auto key = read(file);
    return valid_key(key) ? key : std::string{};
}

bool save_key(const fs::path& file, const std::string& key) {
    std::error_code error;
    if (key.empty()) {
        fs::remove(file, error);
        return !error;
    }
    fs::create_directories(file.parent_path(), error);
    // Closed to others before the key goes in.
    std::ofstream(file, std::ios::binary).close();
    fs::permissions(file, fs::perms::owner_read | fs::perms::owner_write, error);
    std::ofstream out(file, std::ios::binary);
    out << key;
    out.close();
    return static_cast<bool>(out);
}
}  // namespace writer
