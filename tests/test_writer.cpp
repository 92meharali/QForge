#include "writer.hpp"

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include <filesystem>

using namespace qsim;
using nlohmann::json;

namespace {
Circuit bell() { return load_circuit_file(std::string(QFORGE_PRESETS) + "/bell_phi_plus.json").circuit; }

std::string reply(const json& guide) {
    return json{{"status", "completed"},
                {"steps",
                 {{{"type", "thought"}},
                  {{"type", "model_output"}, {"content", {{{"type", "text"}, {"text", guide.dump()}}}}}}}}
        .dump();
}

std::string error(const std::string& text) {
    try {
        writer::parse(text, bell());
    } catch (const writer::Problem& problem) {
        return problem.what();
    }
    return {};
}
}  // namespace

TEST_CASE("The guide request carries the simulator's facts", "[writer]") {
    const auto facts = writer::facts(bell());
    CHECK(facts.find("Gate 1: Hadamard on q0.") != std::string::npos);
    CHECK(facts.find("State: 00 50.0% phase 0, 11 50.0% phase 0.") != std::string::npos);
    CHECK(facts.find("q0 50%, q1 50%") != std::string::npos);

    const auto example = load_circuit_file(std::string(QFORGE_PRESETS) + "/phase_kick.json");
    const auto body = json::parse(writer::request(bell(), {example}, "some-model"));
    CHECK(body["model"] == "some-model");
    CHECK(body["store"] == false);
    CHECK(body["response_format"]["schema"]["required"].size() == 3);
    const auto input = body["input"].get<std::string>();
    CHECK(input.find(example.guide.result) != std::string::npos);
    CHECK(input.find("exactly 2 steps") != std::string::npos);
}

TEST_CASE("Guide replies are checked before use", "[writer]") {
    const auto guide = writer::parse(
        reply({{"intro", "Two qubits \u2014 one\nfate."},
               {"steps", {"It\u2019s a 50% coin.", "Now 73% of tries match."}},
               {"result", "About 49% each."}}),
        bell());
    CHECK(guide.intro == "Two qubits, one fate.");
    CHECK(guide.steps[0] == "It's a 50% coin.");
    CHECK(guide.steps[1].empty());  // the simulator never said 73%
    CHECK(guide.result == "About 49% each.");

    CHECK_FALSE(error(reply({{"intro", "a"}, {"steps", {"only one"}}, {"result", "b"}})).empty());
    CHECK_FALSE(error(reply({{"intro", "a"}})).empty());
    CHECK_FALSE(error("<html>").empty());
    CHECK_FALSE(error("").empty());

    // Google wraps some errors in a list.
    const json refused{{"error", {{"code", 400}, {"message", "API key not valid. Please pass a valid API key."}}}};
    CHECK(error(json::array({refused}).dump()) == "Google did not accept the key.");
    CHECK(error(R"({"error": {"code": 429, "status": "RESOURCE_EXHAUSTED"}})") ==
          "The free limit is used up for now. Try again later.");
}

TEST_CASE("Written guides and the key are kept on disk", "[writer]") {
    const auto folder = std::filesystem::temp_directory_path() / "qforge-writer-test";
    std::filesystem::remove_all(folder);
    const auto circuit = circuit_to_json(bell());
    CHECK_FALSE(writer::load(folder, circuit));
    writer::save(folder, circuit, {"intro", {"one", "two"}, "result"});
    const auto guide = writer::load(folder, circuit);
    REQUIRE(guide);
    CHECK(guide->steps == std::vector<std::string>{"one", "two"});
    CHECK_FALSE(writer::load(folder, circuit + " "));

    const auto file = folder / "key";
    const std::string key = "abcdefghij-KLMNOPQRST_0123.456";
    CHECK(writer::save_key(file, key));
    CHECK(writer::load_key(file) == key);
#ifndef _WIN32
    using std::filesystem::perms;
    CHECK((std::filesystem::status(file).permissions() & (perms::group_all | perms::others_all)) == perms::none);
#endif
    CHECK(writer::save_key(file, ""));
    CHECK(writer::load_key(file).empty());
    CHECK_FALSE(writer::valid_key("too short"));
    CHECK_FALSE(writer::valid_key("abcdefghijklmnopqrstuvwxyz\"\nurl = x"));
    std::filesystem::remove_all(folder);
}
