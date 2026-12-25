#include "guide.hpp"
#include "app.hpp"
#include "explain.hpp"
#include "widgets.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <string>
#include <utility>

namespace ui = ImGui;

namespace {
void heading(const std::string& text) {
    ui::PushFont(kit::heading);
    ui::TextWrapped("%s", text.c_str());
    ui::PopFont();
    ui::Dummy({0, 2});
}

void paragraph(const std::string& text, ImU32 color = theme::text) {
    ui::PushStyleColor(ImGuiCol_Text, color);
    ui::TextWrapped("%s", text.c_str());
    ui::PopStyleColor();
    ui::Dummy({0, 2});
}

void section(const char* name) {
    kit::divide();
    kit::caption(name);
}

std::filesystem::path key_file() { return AppSettings::config_dir() / "gemini.key"; }
std::filesystem::path guide_folder() { return AppSettings::config_dir() / "guides"; }

bool writing(const AppState& app) { return app.guide_job && !app.guide_written; }

// Whether this circuit's text is written by Gemini, on its way, or could be.
void writer_status(AppState& app) {
    if (app.guide_written && !app.guide_ai) return;
    section("Written guide");
    if (app.guide_ai) {
        paragraph("Gemini wrote this text and it can be wrong. What changed always comes from the simulator.", theme::muted);
        if (ui::Button("Write again")) app.write_guide();
    } else if (writing(app)) {
        const int dots = static_cast<int>(ui::GetTime() * 2) % 4;
        paragraph("Gemini is writing a guide for this circuit" + std::string(dots, '.'));
        paragraph("You can start now. The text appears when it is ready.", theme::muted);
    } else if (!app.guide_error.empty()) {
        paragraph(app.guide_error);
        if (ui::Button("Try again")) app.write_guide();
        ui::SameLine();
        if (ui::Button("Change key")) app.show_guide_key = true;
    } else if (static_cast<int>(app.circuit.steps().size()) > writer::max_gates) {
        paragraph("Gemini can write guides for circuits of up to " + std::to_string(writer::max_gates) + " gates.", theme::muted);
    } else {
        paragraph("Gemini can explain why each gate is in your circuit. It needs a free key.", theme::muted);
        if (ui::Button("Add key")) app.show_guide_key = true;
    }
}

void introduction(AppState& app) {
    heading(app.circuit_name);
    paragraph(!app.guide_text.intro.empty() ? app.guide_text.intro
                                : "This walks through your circuit one gate at a time and shows what each one changes.");
    section("How to read the screen");
    paragraph("The table lists every possible result and its chance. In a result like 01, the first digit is q0.",
              theme::muted);
    writer_status(app);
}

void gate(const AppState& app, const qsim::Step& step) {
    const int stage = app.guide_stage;
    heading(explain::title(app.circuit, step));
    paragraph(explain::role(app.circuit, step), theme::muted);
    if (app.guide_written && !app.guide_text.steps[stage - 1].empty())
        paragraph(app.guide_text.steps[stage - 1]);
    else if (writing(app))
        paragraph("Gemini is still writing...", theme::dim);
    const auto* before = app.simulator.checkpoint_state(stage - 1);
    if (!before) return;
    section("What changed");
    for (const auto& line : explain::changes(*before, app.simulator.state(), app.circuit, step)) paragraph(line);
}

void measurement(AppState& app) {
    if (app.shot_histogram.empty()) app.run_shots();  // the number of shots was changed
    heading("The results");
    paragraph("The circuit ran " + std::to_string(app.shot_count) + " times. Each run gives one plain answer.",
              theme::muted);
    auto counts = app.shot_histogram;
    std::sort(counts.begin(), counts.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    constexpr std::size_t shown = 4;
    ui::PushFont(kit::mono);
    int rest = 0;
    for (std::size_t i = 0; i < counts.size(); ++i) {
        if (i >= shown) {
            rest += counts[i].second;
            continue;
        }
        char value[32];
        std::snprintf(value, sizeof(value), "%d times", counts[i].second);
        ui::TextUnformatted(kit::ket(qsim::basis_label(counts[i].first, app.circuit.num_qubits)).c_str());
        kit::align_right(ui::CalcTextSize(value).x);
        ui::TextUnformatted(value);
    }
    ui::PopFont();
    if (rest) paragraph("The other " + std::to_string(counts.size() - shown) + " results: " + std::to_string(rest) + " times",
                        theme::muted);
    section("What it means");
    paragraph(!app.guide_text.result.empty() ? app.guide_text.result
                                : "The counts follow the chances in the table. The more you repeat, the closer they get.");
    if (ui::Button("Try another example")) app.show_preset_browser = true;
}
}  // namespace

void draw_guide(AppState& app) {
    const auto gates = app.circuit.steps();
    const int count = static_cast<int>(gates.size()), stage = app.guide_stage;
    ui::AlignTextToFramePadding();
    if (stage == 0)
        kit::caption("The Wizard guide");
    else if (stage > count)
        kit::caption("Measure");
    else
        kit::caption(("Gate " + std::to_string(stage) + " of " + std::to_string(count)).c_str());
    const ImVec2 at = ui::GetCursorScreenPos();
    const float full = ui::GetContentRegionAvail().x;
    const float part = static_cast<float>(stage) / static_cast<float>(count + 1);
    auto* dl = ui::GetWindowDrawList();
    dl->AddRectFilled(at, {at.x + full, at.y + 3}, theme::gray(38));
    dl->AddRectFilled(at, {at.x + full * kit::ease(kit::EaseGuide, part, part), at.y + 3}, theme::ink);
    ui::Dummy({0, 10});

    constexpr float button = 34;
    ui::BeginChild("text", {0, -button - 10});
    ui::PushFont(kit::reading);
    static int last = -1;
    if (last != stage) ui::SetScrollY(0);
    last = stage;
    if (stage == 0)
        introduction(app);
    else if (stage > count)
        measurement(app);
    else
        gate(app, gates[stage - 1]);
    ui::PopFont();
    ui::EndChild();

    ui::BeginDisabled(stage == 0);
    if (ui::Button("Back", {84, button})) app.guide_to(stage - 1);
    ui::EndDisabled();
    ui::SameLine();
    const char* next = stage > count ? "Done" : stage == count ? "Measure" : stage == 0 ? "Start" : "Next gate";
    if (kit::action(next, true, {-1, button})) stage > count ? app.stop_guide() : app.guide_to(stage + 1);
}

void guide_keys(AppState& app) {
    if (ui::IsKeyPressed(ImGuiKey_Escape))
        app.stop_guide();
    else if (ui::IsKeyPressed(ImGuiKey_RightArrow))
        app.guide_to(app.guide_stage + 1);
    else if (ui::IsKeyPressed(ImGuiKey_LeftArrow))
        app.guide_to(app.guide_stage - 1);
}

void AppState::start_guide() {
    if (circuit.ordered_gates().empty()) return;
    if (guide_stage < 0) {
        guide_initial = initial_state;
        guide_collapse = collapse_on_measure;
        guide_noise = gate_error;
    }
    // The texts describe the usual start, and collapsing or noise would change the state halfway through.
    initial_state = qsim::InitialStatePreset::AllZero;
    collapse_on_measure = false;
    gate_error = 0;
    eraser_mode = false;
    status_message.clear();
    analysis_tab = 0;
    current_tab = AppTab::CircuitEditor;
    sync_simulator();
    guide_stage = 0;
    guide_to(0);

    // The file's own text first, then one written earlier, then a new one.
    const auto open = qsim::circuit_to_json(circuit);
    guide_error.clear();
    guide_ai = false;
    guide_text = {};
    if (open == guide_circuit && guide.steps.size() == circuit.steps().size())
        guide_text = guide;
    else if (auto saved = writer::load(guide_folder(), open); saved && saved->steps.size() == circuit.steps().size()) {
        guide_text = std::move(*saved);
        guide_ai = true;
    }
    guide_written = !guide_text.steps.empty();
    if (!guide_written) write_guide();
}

void AppState::write_guide() {
    guide_error.clear();
    guide_text = {};
    guide_written = guide_ai = false;
    const auto open = qsim::circuit_to_json(circuit);
    if (guide_job && guide_job->circuit == open) return;
    guide_job.reset();
    const auto key = writer::load_key(key_file());
    if (key.empty() || static_cast<int>(circuit.steps().size()) > writer::max_gates) return;
    // Two finished guides show the model the tone and the level of detail.
    std::vector<qsim::CircuitDocument> examples;
    for (const char* name : {"phase_kick.json", "vqc_demo.json"}) {
        try {
            examples.push_back(qsim::load_circuit_file((std::filesystem::path(presets_dir) / name).string()));
        } catch (const std::exception&) {
            // It works without them too.
        }
    }
    guide_job = writer::start(circuit, key, std::move(examples), guide_folder());
}

// Picks up the answer. One for a circuit that is no longer open stays on disk for later.
void AppState::check_guide() {
    if (!guide_job || !guide_job->done) return;
    const auto job = std::exchange(guide_job, nullptr);
    if (guide_stage < 0 || guide_written || job->circuit != qsim::circuit_to_json(circuit)) return;
    guide_error = job->error;
    if (!guide_error.empty()) return;
    guide_text = job->guide;
    guide_written = guide_ai = true;
}

void draw_guide_key(AppState& app) {
    static std::array<char, 256> input{};
    static std::string message;
    if (app.show_guide_key && !ui::IsPopupOpen("Gemini key")) {
        input.fill(0);
        message.clear();
        ui::OpenPopup("Gemini key");
    }
    ui::SetNextWindowPos(ui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, {.5f, .5f});
    ui::PushStyleVar(ImGuiStyleVar_WindowPadding, {24, 18});
    const bool open = ui::BeginPopupModal("Gemini key", &app.show_guide_key, ImGuiWindowFlags_AlwaysAutoResize);
    ui::PopStyleVar();
    if (!open) return;
    constexpr float width = 380;
    const bool saved = !writer::load_key(key_file()).empty();
    ui::PushTextWrapPos(ui::GetCursorPosX() + width);
    ui::TextUnformatted("With a free key from Google, Gemini writes the guide for circuits you build yourself.");
    ui::Dummy({width, 2});
    kit::caption(saved ? "A key is saved. Paste another to replace it." : "Paste your key");
    ui::SetNextItemWidth(width);
    if (ui::IsWindowAppearing()) ui::SetKeyboardFocusHere();
    bool save = ui::InputText("##key", input.data(), input.size(),
                              ImGuiInputTextFlags_Password | ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CharsNoBlank);
    if (!message.empty()) ui::TextUnformatted(message.c_str());
    save |= kit::action("Save", true, {90, 30});
    ui::SameLine();
    if (ui::Button("Get a free key", {0, 30})) open_external_url("https://aistudio.google.com/apikey");
    if (saved) {
        ui::SameLine();
        if (ui::Button("Remove", {0, 30})) {
            writer::save_key(key_file(), {});
            app.show_guide_key = false;
        }
    }
    kit::divide();
    kit::caption("Only the circuit's gates and results go to Google. On the free plan, Google may use them to improve its "
                 "products. The key stays in a file on this computer.");
    ui::PopTextWrapPos();
    if (save) {
        const std::string key = input.data();
        if (!writer::valid_key(key))
            message = "That doesn't look like a complete key.";
        else if (!writer::save_key(key_file(), key))
            message = "Couldn't save the key.";
        else {
            app.show_guide_key = false;
            if (app.guide_stage >= 0 && !app.guide_written) app.write_guide();
        }
    }
    if (!app.show_guide_key) {
        input.fill(0);
        ui::CloseCurrentPopup();
    }
    ui::EndPopup();
}

void AppState::guide_to(int stage) {
    const int last = simulator.total_steps() + 1;
    stage = std::clamp(stage, 0, last);
    if (stage == guide_stage && stage == last) return;
    guide_stage = stage;
    seek(stage);
    if (stage > 0 && stage < last) {
        // The sphere follows the qubit the gate acts on.
        const auto step = circuit.steps()[stage - 1];
        const auto& op = step.ops.back();
        inspected_qubit = op.qubit3 >= 0 ? op.qubit3 : op.qubit2 >= 0 ? op.qubit2 : op.qubit;
    }
    if (stage == last) run_shots();
}

// Gives the settings back without touching the simulator, for callers about to change the circuit.
void AppState::leave_guide() {
    if (guide_stage < 0) return;
    guide_stage = -1;
    initial_state = guide_initial;
    collapse_on_measure = guide_collapse;
    gate_error = guide_noise;
}

void AppState::stop_guide() {
    if (guide_stage < 0) return;
    leave_guide();
    sync_simulator();
    seek(simulator.total_steps());
}
