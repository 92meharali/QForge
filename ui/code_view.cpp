#include "code_view.hpp"

#include "app.hpp"
#include "gate_art.hpp"
#include "widgets.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <thread>
#include <utility>
#include <vector>

namespace ui = ImGui;
namespace fs = std::filesystem;
using namespace theme;
using runner::Phase;

namespace {
constexpr float gutter = 44;

fs::path python_home() { return AppSettings::config_dir() / "python"; }

fs::path file_for(int library) {
    // Next to the profile's circuits, so every profile keeps its own code.
    return AppSettings::settings_path().parent_path() / "code" / (library ? "pennylane.py" : "qiskit.py");
}

qsim::Framework framework(int library) { return library ? qsim::Framework::PennyLane : qsim::Framework::Qiskit; }

void clear_result(CodeState::Page& page) {
    page.error.clear();
    page.note.clear();
    page.output.clear();
    page.line = 0;
    page.missing = false;
    page.packages.clear();
}

void run(AppState& app) {
    auto& code = app.code;
    if (code.job) return;
    clear_result(code.page());
    save_code(app);
    code.job = runner::run(code.page().text, framework(code.library), app.settings.python_path, python_home());
}

struct Typing {
    std::string* text;
    int cursor = 0;
    int length = 0;
    bool command = false;  // Cmd+Enter runs the code and must not add a line
};

int typed(ImGuiInputTextCallbackData* data) {
    auto& typing = *static_cast<Typing*>(data->UserData);
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
        typing.text->resize(static_cast<std::size_t>(data->BufTextLen));
        data->Buf = typing.text->data();
    } else if (data->EventFlag == ImGuiInputTextFlags_CallbackCharFilter) {
        return typing.command && data->EventChar == '\n';
    } else if (data->EventFlag == ImGuiInputTextFlags_CallbackEdit) {
        const int at = data->CursorPos;
        if (at < 1 || data->BufTextLen != typing.length + 1) return 0;
        if (data->Buf[at - 1] == '\t') {
            data->DeleteChars(at - 1, 1);
            data->InsertChars(at - 1, "    ");
        } else if (data->Buf[at - 1] == '\n') {
            // A new line starts where the last one did, one step in after a colon.
            int start = at - 1;
            while (start > 0 && data->Buf[start - 1] != '\n') --start;
            std::string indent;
            for (int i = start; i < at - 1 && data->Buf[i] == ' '; ++i) indent += ' ';
            if (at >= 2 && data->Buf[at - 2] == ':') indent += "    ";
            if (!indent.empty()) data->InsertChars(at, indent.c_str());
        }
    } else {
        typing.cursor = data->CursorPos;
        typing.length = data->BufTextLen;
    }
    return 0;
}

void editor(AppState& app, float height) {
    auto& code = app.code;
    auto& page = code.page();
    static Typing typing;
    static int last_cursor = -1;
    typing.text = &page.text;
    typing.command = ui::GetIO().KeySuper || ui::GetIO().KeyCtrl;

    ui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    ui::BeginChild("editor", {0, height}, 0, ImGuiWindowFlags_HorizontalScrollbar);
    ui::PopStyleVar();
    ui::PushFont(kit::mono);
    const float row = ui::GetTextLineHeight(), letter = ui::CalcTextSize("0").x;
    const ImVec2 at = ui::GetCursorScreenPos(), view = ui::GetContentRegionAvail();
    int lines = 1;
    std::size_t longest = 0, begin = 0;
    for (std::size_t end; (end = page.text.find('\n', begin)) != std::string::npos; begin = end + 1, ++lines)
        longest = std::max(longest, end - begin);
    longest = std::max(longest, page.text.size() - begin);

    auto* dl = ui::GetWindowDrawList();
    const float full = std::max(view.x, gutter + letter * static_cast<float>(longest + 3));
    if (page.line > 0) dl->AddRectFilled({at.x, at.y + row * static_cast<float>(page.line - 1)},
                                         {at.x + full, at.y + row * static_cast<float>(page.line)}, gray(44), 2);
    const int first = std::max(1, static_cast<int>(ui::GetScrollY() / row));
    for (int i = first; i <= lines && static_cast<float>(i - first) * row < view.y + 2 * row; ++i) {
        const auto number = std::to_string(i);
        dl->AddText({at.x + gutter - 16 - letter * static_cast<float>(number.size()), at.y + row * static_cast<float>(i - 1)},
                    i == page.line ? ink : dim, number.c_str());
    }

    ui::SetCursorScreenPos({at.x + gutter, at.y});
    ui::PushStyleVar(ImGuiStyleVar_FramePadding, {0, 0});
    ui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0);
    // Tall enough for all lines, so this child does the scrolling and the line numbers stay in step.
    const ImVec2 size{full - gutter, std::max(view.y, row * static_cast<float>(lines + 2))};
    constexpr auto flags = ImGuiInputTextFlags_AllowTabInput | ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_CallbackEdit |
                           ImGuiInputTextFlags_CallbackAlways | ImGuiInputTextFlags_CallbackCharFilter;
    ui::PushID(code.library);
    if (ui::InputTextMultiline("##code", page.text.data(), page.text.capacity() + 1, size, flags, typed, &typing)) {
        page.own = true;
        page.circuit.clear();
        page.set_aside.clear();
        page.line = 0;
        page.error.clear();
        page.missing = false;
        page.packages.clear();
    }
    const bool active = ui::IsItemActive();
    ui::PopID();
    ui::PopStyleVar(2);
    if (active && typing.cursor != last_cursor) {
        last_cursor = typing.cursor;
        const auto cursor = std::min(static_cast<std::size_t>(typing.cursor), page.text.size());
        const auto line = std::count(page.text.begin(), page.text.begin() + static_cast<std::ptrdiff_t>(cursor), '\n');
        const auto start = cursor ? page.text.rfind('\n', cursor - 1) : std::string::npos;
        const float y = row * static_cast<float>(line);
        const float x = gutter + letter * static_cast<float>(cursor - (start == std::string::npos ? 0 : start + 1));
        if (y < ui::GetScrollY()) ui::SetScrollY(y);
        if (y + 2 * row > ui::GetScrollY() + view.y) ui::SetScrollY(y + 2 * row - view.y);
        if (x - gutter < ui::GetScrollX()) ui::SetScrollX(std::max(0.f, x - gutter - 40));
        if (x + 20 > ui::GetScrollX() + view.x) ui::SetScrollX(x + 60 - view.x);
    }
    ui::PopFont();
    ui::EndChild();
}

void use_circuit(AppState& app, const std::string& circuit) {
    auto& page = app.code.page();
    page.text = qsim::circuit_to_code(app.circuit, framework(app.code.library));
    page.circuit = circuit;
    page.own = false;
    clear_result(page);
}

// One short line on where things stand, with what to do about it.
void status(AppState& app, const std::string& circuit) {
    auto& code = app.code;
    auto& page = code.page();
    const char* name = runner::library(framework(code.library));
    if (code.job) {
        const char* what = "Running...";
        std::string text;
        if (code.job->phase == Phase::Looking) what = "Looking for Python...";
        if (code.job->phase == Phase::Installing) {
            text = "Installing " + (code.job->packages.empty() ? std::string(runner::library(code.job->framework)) : code.job->packages[0]) + ". This can take a few minutes.";
            what = text.c_str();
        }
        kit::caption(what);
        return;
    }
    if (!page.error.empty()) {
        const std::string where = page.line > 0 ? "Line " + std::to_string(page.line) + ". " : "";
        ui::PushTextWrapPos(0);
        ui::TextUnformatted((where + page.error).c_str());
        ui::PopTextWrapPos();
        if (page.missing || !page.packages.empty()) {
            if (ui::Button(("Install " + (page.packages.empty() ? std::string(name) : page.packages[0])).c_str())) {
                const auto packages = page.packages;
                clear_result(page);
                code.job = runner::install(framework(code.library), python_home(), packages);
            }
            kit::tip("Downloads it into QForge's own folder. Your other Python setups stay as they are.");
            ui::SameLine();
            if (ui::Button("Choose Python...")) code.show_python = true;
        }
        return;
    }
    if (!page.own)
        kit::caption("This code follows your circuit. Change it and press Run.");
    else if (page.circuit.empty())
        kit::caption("Press Run to draw this code.");
    else if (page.circuit != circuit)
        kit::caption("The circuit has changed since this code ran.");
    else
        kit::caption(page.note.empty() ? ("Drawn with " + page.version + ".").c_str() : page.note.c_str());
}

void source(AppState& app, GLFWwindow* window) {
    auto& code = app.code;
    // The user's own code doesn't care about sliders and open blocks. Code that follows the circuit does.
    auto now = [&] { return code.page().own ? qsim::circuit_key(app.circuit) : qsim::circuit_to_json(app.circuit); };
    auto circuit = now();
    if (!code.page().own && code.page().circuit != circuit) use_circuit(app, circuit);

    const ImVec2 at = ui::GetCursorScreenPos();
    const float full = ui::GetContentRegionAvail().x;
    code.library = kit::tabs(3, {"Qiskit", "PennyLane"}, code.library, 28);
    auto& page = code.page();
    circuit = now();
    if (!page.own && page.circuit != circuit) use_circuit(app, circuit);
    const float run_width = 74, copy = kit::button_width("Copy");
    ui::SetCursorScreenPos({at.x + full - run_width - copy - 6, at.y});
    if (ui::Button("Copy")) {
        glfwSetClipboardString(window, page.text.c_str());
        app.status_message = "Copied the code.";
    }
    ui::SameLine(0, 6);
    const bool keys = (ui::GetIO().KeySuper || ui::GetIO().KeyCtrl) && ui::IsKeyPressed(ImGuiKey_Enter, false) &&
                      !ui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup);
    if (code.job) {
        if (ui::Button("Stop", {run_width, 0})) code.job->stop = true;
    } else if (kit::action("Run", true, {run_width, 0}) || keys) {
        run(app);
    }
    if (!code.job) kit::tip(ui::GetIO().ConfigMacOSXBehaviors ? "Cmd+Enter" : "Ctrl+Enter");
    ui::Dummy({0, 4});

    const float foot = !code.job && !page.error.empty() ? (page.missing || !page.packages.empty() ? 92.f : 68.f) : 46.f;
    editor(app, ui::GetContentRegionAvail().y - foot);
    kit::hline(ui::GetCursorScreenPos(), full);
    ui::Dummy({0, 3});
    const ImVec2 low = ui::GetCursorScreenPos();
    const char* swap = page.own ? "Use the circuit's code" : !page.set_aside.empty() ? "Bring back my code" : nullptr;
    const float side = swap && !code.job && page.error.empty() ? kit::button_width(swap) + 12 : 0;
    ui::BeginChild("status", {full - side, 0});
    ui::AlignTextToFramePadding();
    status(app, circuit);
    ui::EndChild();
    if (side > 0) {
        ui::SetCursorScreenPos({low.x + full - side + 12, low.y});
        if (ui::Button(swap)) {
            if (page.own) {
                page.set_aside = page.text;
                use_circuit(app, qsim::circuit_to_json(app.circuit));
            } else {
                page.text = std::exchange(page.set_aside, {});
                page.own = true;
                page.circuit.clear();
            }
        }
    }
}

void preview(AppState& app) {
    const auto& circuit = app.circuit;
    const std::string stats = std::to_string(circuit.num_qubits) + " qubits, " + std::to_string(circuit.gate_count()) +
                              (circuit.gate_count() == 1 ? " gate" : " gates");
    ui::PushFont(kit::reading);
    ui::TextUnformatted("Circuit");
    ui::PopFont();
    ui::SameLine(0, 12);
    kit::caption(stats.c_str());
    kit::corner(kit::button_width("Open"), 22);
    if (ui::Button("Open")) app.current_tab = AppTab::CircuitEditor;
    kit::tip("Edit it, step through it or ask the wizard");
    ui::Dummy({0, 2});

    ui::BeginChild("drawing", {0, 0}, 0, ImGuiWindowFlags_HorizontalScrollbar);
    const ImVec2 at = ui::GetCursorScreenPos(), room = ui::GetContentRegionAvail();
    constexpr float names = 36;
    const auto columns = static_cast<float>(std::max(1, circuit.num_columns())), rows = static_cast<float>(circuit.num_qubits);
    const float dy = std::clamp((room.y - 12) / rows, 34.f, 64.f);
    const float dx = std::clamp((room.x - names - 8) / columns, 40.f, 62.f);
    const float width = std::max(room.x, names + columns * dx + 8), height = std::max(room.y, rows * dy + 8);
    const art::Wires wires{at.y + (height - dy * (rows - 1)) / 2, dy, std::min(1.f, dy / 40), true};
    auto* dl = ui::GetWindowDrawList();
    for (int q = 0; q < circuit.num_qubits; ++q) {
        const auto name = "q" + std::to_string(q);
        dl->AddText({at.x, wires.y(q) - ui::GetFontSize() / 2}, muted, name.c_str());
        dl->AddLine({at.x + names, wires.y(q)}, {at.x + width, wires.y(q)}, dim, 1);
    }
    const float left = at.x + names;
    art::gates(dl, circuit, [&](int c) { return left + (static_cast<float>(c) + .5f) * dx; }, dx, wires);
    ui::InvisibleButton("gates", {width, height - 4});
    int block = -1;
    bool open = false;
    if (ui::IsItemHovered()) {
        const auto mouse = ui::GetMousePos();
        const int column = static_cast<int>(std::floor((mouse.x - left) / dx)), q = static_cast<int>(std::round((mouse.y - wires.first) / dy));
        if (const auto op = column >= 0 && q >= 0 && q < circuit.num_qubits ? circuit.op_at(q, column) : std::nullopt) {
            block = circuit.closed_block(*op);
            open = block >= 0;
            if (!open) block = op->block;
        }
        if (block >= 0) ui::SetTooltip("%s\nClick to %s", circuit.blocks[block].name.c_str(), open ? "open" : "close");
    }
    const bool clicked = block >= 0 && ui::IsItemClicked();
    ui::EndChild();
    if (clicked) {
        const auto tab = app.current_tab;
        app.set_block(block, open);
        app.current_tab = tab;
    }
}

void chances(const AppState& app) {
    ui::TextUnformatted("Chances");
    ui::Dummy({0, 2});
    const auto& state = app.simulator.state();
    std::vector<std::pair<double, int>> found;
    for (int i = 0; i < static_cast<int>(state.size()); ++i)
        if (const double p = state.probability(i); p > 5e-4) found.push_back({p, i});
    std::stable_sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first > b.first + 1e-9; });
    ui::BeginChild("states");
    auto* dl = ui::GetWindowDrawList();
    constexpr std::size_t most = 64;
    for (std::size_t i = 0; i < std::min(most, found.size()); ++i) {
        const auto [p, index] = found[i];
        const ImVec2 at = ui::GetCursorScreenPos();
        const float full = ui::GetContentRegionAvail().x;
        const auto label = kit::ket(qsim::basis_label(index, state.num_qubits()));
        char value[16];
        std::snprintf(value, sizeof(value), "%.1f%%", 100 * p);
        ui::PushFont(kit::mono);
        const float left = ui::CalcTextSize(label.c_str()).x + 16, right = 62;
        dl->AddText(at, theme::text, label.c_str());
        dl->AddText({at.x + full - ui::CalcTextSize(value).x, at.y}, theme::text, value);
        ui::PopFont();
        const float room = full - left - right, y = at.y + 9;
        if (room > 8) {
            dl->AddRectFilled({at.x + left, y - 4}, {at.x + left + room, y + 4}, gray(34));
            const auto hue = app.simulator.mixed()
                                 ? ink
                                 : phase(static_cast<float>(std::arg(state.amplitudes()[static_cast<std::size_t>(index)])));
            dl->AddRectFilled({at.x + left, y - 4}, {at.x + left + std::max(2.f, room * static_cast<float>(p)), y + 4}, hue);
        }
        ui::Dummy({full, 21});
    }
    if (found.size() > most) kit::caption((std::to_string(found.size() - most) + " more").c_str());
    ui::EndChild();
}

void output(const std::string& text) {
    ui::TextUnformatted("Output");
    kit::tip("What your code printed");
    ui::Dummy({0, 2});
    ui::BeginChild("printed");
    ui::PushFont(kit::mono);
    ui::PushTextWrapPos(0);
    ui::TextUnformatted(text.c_str());
    ui::PopTextWrapPos();
    ui::PopFont();
    ui::EndChild();
}

void choose_python(AppState& app) {
    static std::array<char, 1024> path{};
    static std::string message;
    if (app.code.show_python && !ui::IsPopupOpen("Python")) {
        std::snprintf(path.data(), path.size(), "%s", app.settings.python_path.c_str());
        message.clear();
        ui::OpenPopup("Python");
    }
    ui::SetNextWindowPos(ui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, {.5f, .5f});
    ui::PushStyleVar(ImGuiStyleVar_WindowPadding, {24, 18});
    const bool open = ui::BeginPopupModal("Python", &app.code.show_python, ImGuiWindowFlags_AlwaysAutoResize);
    ui::PopStyleVar();
    if (!open) return;
    constexpr float width = 420;
    ui::PushTextWrapPos(ui::GetCursorPosX() + width);
    ui::TextUnformatted("Paste the full path of the Python you use for quantum code. Leave it empty and QForge finds one itself.");
    ui::PopTextWrapPos();
    ui::Dummy({width, 2});
    ui::SetNextItemWidth(width);
    if (ui::IsWindowAppearing()) ui::SetKeyboardFocusHere();
    bool save = ui::InputTextWithHint("##path", "/path/to/env/bin/python", path.data(), path.size(), ImGuiInputTextFlags_EnterReturnsTrue);
    if (!message.empty()) ui::TextUnformatted(message.c_str());
    save |= kit::action("Save", true, {90, 30});
    if (save) {
        std::error_code ignored;
        const std::string chosen = path.data();
        if (!chosen.empty() && !fs::is_regular_file(chosen, ignored)) {
            message = "There is no file at that path.";
        } else {
            app.settings.python_path = chosen;
            app.settings.save();
            app.code.show_python = false;
            for (auto& page : app.code.pages)
                if (page.missing || !page.packages.empty()) clear_result(page);
        }
    }
    if (!app.code.show_python) ui::CloseCurrentPopup();
    ui::EndPopup();
}
}  // namespace

void draw_knobs(AppState& app) {
    static qsim::Circuit before;
    const auto& knobs = app.circuit.knobs;
    float names = 0;
    for (const auto& knob : knobs) names = std::max(names, ui::CalcTextSize(knob.name.c_str()).x);
    names = std::min(names, ui::GetContentRegionAvail().x * .4f) + 14;
    ui::BeginChild("knobs");
    const float x = ui::GetCursorPosX();
    for (int i = 0; i < static_cast<int>(knobs.size()); ++i) {
        ui::PushID(i);
        ui::AlignTextToFramePadding();
        ui::TextUnformatted(knobs[i].name.c_str());
        ui::SameLine(x + names);
        ui::SetNextItemWidth(-1);
        const auto old = app.circuit;
        float value = static_cast<float>(knobs[i].value);
        const float most = std::max(kit::tau, std::abs(value));
        const bool moved = ui::SliderFloat("##value", &value, -most, most, "%.3f", ImGuiSliderFlags_AlwaysClamp);
        if (ui::IsItemActivated()) before = old;
        const bool done = ui::IsItemDeactivatedAfterEdit();
        if (moved) app.move_knob(i, value);
        if (done) app.keep_knobs(before);
        ui::PopID();
    }
    ui::EndChild();
}

void draw_code(AppState& app) {
    const ImVec2 origin = ui::GetCursorScreenPos(), size = ui::GetContentRegionAvail();
    const float left = std::floor(std::max(380.f, size.x * .52f)), right = size.x - left - 1;
    kit::pane("source", origin, {left, size.y}, [&] { source(app, glfwGetCurrentContext()); });
    kit::vline({origin.x + left, origin.y}, size.y);
    const float x = origin.x + left + 1;
    float top = std::floor(std::clamp(110 + 60.f * static_cast<float>(app.circuit.num_qubits), size.y * .4f, size.y * .6f));
    kit::pane("circuit", {x, origin.y}, {right, top}, [&] { preview(app); });
    kit::hline({x, origin.y + top}, right);
    const std::string printed = app.code.page().output;
    // Sliders come right under the circuit they change.
    float values = 0;
    if (const auto count = app.circuit.knobs.size()) {
        values = std::floor(std::min(56 + 34 * static_cast<float>(count), (size.y - top) * .45f));
        kit::pane("values", {x, origin.y + top + 1}, {right, values}, [&] {
            ui::TextUnformatted("Parameters");
            kit::tip("Move one and the chances follow");
            draw_knobs(app);
        });
        kit::hline({x, origin.y + top + 1 + values}, right);
        top += values + 1;
    }
    const float low = size.y - top - 1, half = printed.empty() ? low : std::floor(low / 2);
    kit::pane("chances", {x, origin.y + top + 1}, {right, half}, [&] { chances(app); });
    if (!printed.empty()) {
        kit::hline({x, origin.y + top + 1 + half}, right);
        kit::pane("output", {x, origin.y + top + 2 + half}, {right, low - half - 1}, [&] { output(printed); });
    }
    choose_python(app);
}

void check_code(AppState& app) {
    auto& code = app.code;
    if (!code.job || !code.job->done) return;
    const auto job = std::exchange(code.job, nullptr);
    auto& page = code.pages[job->framework == qsim::Framework::PennyLane];
    page.output = job->output;
    page.error = job->error;
    page.line = job->line;
    page.missing = job->missing;
    if (!job->install) page.packages = job->packages;
    if (job->install) {
        if (!page.error.empty()) return;
        app.settings.python_path.clear();  // so the new one gets used
        app.status_message = (job->packages.empty() ? std::string(runner::library(job->framework)) : job->packages[0]) + " is ready. Press Run.";
        return;
    }
    if (!page.error.empty()) return;
    const auto tab = app.current_tab;
    try {
        app.replace_circuit(job->circuit, std::string("From ") + runner::library(job->framework), {}, true);
    } catch (const std::exception& problem) {
        page.error = problem.what();
        return;
    }
    app.current_tab = tab;
    app.seek(app.simulator.total_steps());
    page.own = true;
    page.circuit = qsim::circuit_key(app.circuit);
    page.note = job->note;
    page.version = job->version;
}

void load_code(AppState& app) {
    for (int i : {0, 1}) {
        app.code.pages[i] = {};
        std::ifstream in(file_for(i), std::ios::binary);
        std::string text{std::istreambuf_iterator<char>(in), {}};
        if (text.empty()) continue;
        app.code.pages[i].text = std::move(text);
        app.code.pages[i].own = true;
    }
}

void save_code(const AppState& app) {
    std::error_code ignored;
    for (int i : {0, 1}) {
        const auto& page = app.code.pages[i];
        const auto& text = page.own ? page.text : page.set_aside;
        const auto file = file_for(i);
        if (text.empty()) {
            fs::remove(file, ignored);
            continue;
        }
        fs::create_directories(file.parent_path(), ignored);
        std::ofstream(file, std::ios::binary) << text;
    }
}

void stop_code(AppState& app) {
    if (!app.code.job) return;
    app.code.job->stop = true;
    for (int i = 0; i < 100 && !app.code.job->done; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
}
