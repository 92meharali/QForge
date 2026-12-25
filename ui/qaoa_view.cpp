#include "qaoa_view.hpp"
#include "app.hpp"
#include "widgets.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace ui = ImGui;

namespace {

constexpr double gamma_max = 3.14159265;
constexpr double beta_max = 1.57079632;

using Solutions = std::vector<qsim::QAOAExperiment::SolutionOutcome>;

int picked_node = -1;
int previewed_partition = -1;

std::string number(const char* format, double value) {
    char out[48];
    std::snprintf(out, sizeof(out), format, value);
    return out;
}

ImU32 side_color(int value) { return value ? theme::side_one : theme::side_zero; }

void setup(AppState& app) {
    kit::caption("Graph");
    const char* names[] = {"Triangle", "4-cycle", "Bowtie", "3-regular", "Custom"};
    for (int i = 0; i < IM_ARRAYSIZE(names); ++i)
        if (kit::choice(names[i], static_cast<int>(app.qaoa_graph_preset) == i)) {
            app.qaoa_graph_preset = static_cast<QAOAGraphPreset>(i);
            picked_node = -1;
            app.sync_qaoa_graph();
        }
    if (app.qaoa_graph_preset == QAOAGraphPreset::Custom) {
        int n = app.qaoa_graph.num_nodes();
        ui::SetNextItemWidth(-62);
        if (ui::SliderInt("Nodes", &n, 2, 8, "%d", ImGuiSliderFlags_AlwaysClamp)) {
            app.qaoa_graph.set_num_nodes(n);
            picked_node = -1;
            app.sync_qaoa_graph();
        }
    }

    kit::divide();
    kit::caption("Circuit");
    ui::SetNextItemWidth(-62);
    if (ui::SliderInt("Layers", &app.qaoa_layers, 1, 4, "%d", ImGuiSliderFlags_AlwaysClamp)) {
        app.qaoa_experiment->set_layers(app.qaoa_layers);
        app.reset_qaoa_session();
    }

    kit::divide();
    kit::caption("Optimizer");
    const char* optimizers[] = {"Adam", "Gradient descent", "Nelder-Mead", "SPSA"};
    for (int i = 0; i < IM_ARRAYSIZE(optimizers); ++i)
        if (kit::choice(optimizers[i], static_cast<int>(app.qaoa_opt_config.kind) == i)) {
            app.qaoa_opt_config.kind = static_cast<qsim::OptimizerKind>(i);
            app.qaoa_session->set_config(app.qaoa_opt_config);
        }
    ui::Dummy({0, 1});
    float rate = static_cast<float>(app.qaoa_opt_config.learning_rate);
    ui::SetNextItemWidth(-62);
    if (ui::SliderFloat("Rate", &rate, .005f, .3f, "%.3f", ImGuiSliderFlags_AlwaysClamp)) {
        app.qaoa_opt_config.learning_rate = rate;
        app.qaoa_session->set_config(app.qaoa_opt_config);
    }
    bool shots = ui::Checkbox("Shot noise", &app.qaoa_shot_mode);
    if (app.qaoa_shot_mode) {
        ui::SetNextItemWidth(-62);
        shots |= ui::SliderInt("Shots", &app.qaoa_shots, 256, 8192, "%d", ImGuiSliderFlags_AlwaysClamp);
    }
    if (shots) app.qaoa_experiment->set_shots(app.qaoa_shot_mode ? app.qaoa_shots : 0);
}

void head(AppState& app, double max_cut) {
    auto& session = *app.qaoa_session;
    ui::PushFont(kit::heading);
    ui::TextUnformatted("Max cut");
    ui::PopFont();
    ui::SameLine(0, 14);
    ui::SetCursorPosY(ui::GetCursorPosY() + 5);
    kit::caption(session.is_converged() ? "Converged" : app.qaoa_auto_running ? "Running" : "");
    const char* run = app.qaoa_auto_running ? "Pause" : "Run";
    kit::corner(64 + kit::button_width("Step") + kit::button_width("Reset") +
                    kit::button_width("Open circuit") + 18,
                kit::heading->FontSize);
    if (kit::action(run, true, {64, 0})) app.qaoa_auto_running = !app.qaoa_auto_running;
    ui::SameLine(0, 6);
    if (ui::Button("Step")) session.step();
    ui::SameLine(0, 6);
    if (ui::Button("Reset")) app.reset_qaoa_session();
    ui::SameLine(0, 6);
    if (ui::Button("Open circuit")) app.push_qaoa_to_editor();
    kit::tip("Open the best circuit in the editor");
    ui::Dummy({0, 2});
    // Opening the circuit or resetting replaces the session, so read it again.
    const double cut = -app.qaoa_session->current_cost();
    const double ratio = max_cut > 0 ? std::clamp(cut / max_cut, 0., 1.) : 1;
    kit::metrics({{"Expected cut", number("%.2f", cut) + " of " + number("%.0f", max_cut)},
                  {"Of the best", number("%.1f%%", 100 * ratio)},
                  {"Iteration", std::to_string(app.qaoa_session->current_iteration())}});
}

void graph(AppState& app, int partition) {
    kit::title("Graph");
    const ImVec2 at = ui::GetCursorScreenPos(), size = ui::GetContentRegionAvail();
    auto* dl = ui::GetWindowDrawList();
    const int n = app.qaoa_graph.num_nodes();
    const float radius = std::max(40.f, std::min(size.x, size.y - 24) / 2 - 26);
    const ImVec2 center{at.x + size.x / 2, at.y + (size.y - 24) / 2};
    std::vector<ImVec2> nodes(n);
    for (int i = 0; i < n; ++i) {
        const float angle = kit::tau * i / n - kit::tau / 4;
        nodes[i] = {center.x + radius * std::cos(angle), center.y + radius * std::sin(angle)};
    }
    auto value = [&](int q) { return qsim::qubit_value(partition, n, q); };
    for (const auto& edge : app.qaoa_graph.edges()) {
        if (edge.u >= n || edge.v >= n) continue;
        const bool cut = value(edge.u) != value(edge.v);
        dl->AddLine(nodes[edge.u], nodes[edge.v], cut ? theme::ink : theme::gray(62), cut ? 2.5f : 1.5f);
    }
    int toggle_u = -1, toggle_v = -1;
    for (int i = 0; i < n; ++i) {
        ui::PushID(i);
        ui::SetCursorScreenPos({nodes[i].x - 20, nodes[i].y - 20});
        if (ui::InvisibleButton("node", {40, 40})) {
            if (picked_node < 0)
                picked_node = i;
            else {
                if (picked_node != i) {
                    toggle_u = picked_node;
                    toggle_v = i;
                }
                picked_node = -1;
            }
        }
        const bool hot = ui::IsItemHovered();
        kit::tip(picked_node < 0 ? "Click two nodes to add or remove an edge" : "Click a second node");
        ui::PopID();
        dl->AddCircleFilled(nodes[i], 22, theme::paper);
        dl->AddCircleFilled(nodes[i], 18, side_color(value(i)), 40);
        if (hot || picked_node == i) dl->AddCircle(nodes[i], 22, theme::ink, 40, 1.5f);
        const auto label = "q" + std::to_string(i);
        const ImVec2 s = ui::CalcTextSize(label.c_str());
        dl->AddText({nodes[i].x - s.x / 2, nodes[i].y - s.y / 2}, value(i) ? IM_COL32_BLACK : IM_COL32_WHITE,
                    label.c_str());
    }
    if (picked_node >= 0 && picked_node < n) dl->AddLine(nodes[picked_node], ui::GetMousePos(), theme::dim, 1);
    const auto caption = kit::ket(qsim::basis_label(partition, n)) + " cuts " +
                         number("%.0f", app.qaoa_graph.evaluate_cut(partition)) + " of " +
                         std::to_string(app.qaoa_graph.edges().size()) + " edges";
    dl->AddText({center.x - ui::CalcTextSize(caption.c_str()).x / 2, at.y + size.y - 17}, theme::muted,
                caption.c_str());
    ui::SetCursorScreenPos(at);
    ui::Dummy(size);
    if (toggle_u < 0) return;
    if (!app.qaoa_graph.remove_edge(toggle_u, toggle_v)) app.qaoa_graph.add_edge(toggle_u, toggle_v);
    app.qaoa_graph_preset = QAOAGraphPreset::Custom;
    app.sync_qaoa_graph();
}

void partitions(AppState& app, const Solutions& solutions) {
    kit::title("Likely partitions");
    previewed_partition = -1;
    const int n = app.qaoa_graph.num_nodes();
    if (!ui::BeginTable("partitions", 3, ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerH)) return;
    ui::TableSetupScrollFreeze(0, 1);
    ui::TableSetupColumn("Partition", ImGuiTableColumnFlags_WidthFixed, 34 + 10.f * n);
    ui::TableSetupColumn("Probability", ImGuiTableColumnFlags_WidthStretch);
    ui::TableSetupColumn("Cut", ImGuiTableColumnFlags_WidthFixed, 72);
    ui::PushStyleColor(ImGuiCol_Text, theme::muted);
    ui::TableHeadersRow();
    ui::PopStyleColor();
    ui::PushFont(kit::mono);
    auto* dl = ui::GetWindowDrawList();
    for (const auto& s : solutions) {
        ui::PushID(s.bitstring);
        ui::TableNextRow(0, 28);
        ui::TableNextColumn();
        const ImVec2 at = ui::GetCursorScreenPos();
        ui::Selectable("##row", false, ImGuiSelectableFlags_SpanAllColumns, {0, 18});
        if (ui::IsItemHovered()) previewed_partition = s.bitstring;
        for (int q = 0; q < n; ++q) {
            const int bit = qsim::qubit_value(s.bitstring, n, q);
            const float x = at.x + 5 + q * 11.f;
            dl->AddRectFilled({x - 4, at.y + 1}, {x + 5, at.y + 17}, side_color(bit), 2);
        }
        ui::TableNextColumn();
        const ImVec2 bar = ui::GetCursorScreenPos();
        const float w = ui::GetContentRegionAvail().x - 66, mid = bar.y + 8;
        const float shown =
            kit::ease(kit::EaseSolution + ImGuiID(s.bitstring), static_cast<float>(s.probability), 0, .0005f);
        if (w > 8) {
            dl->AddRectFilled({bar.x, mid - 2}, {bar.x + w, mid + 2}, theme::gray(34));
            dl->AddRectFilled({bar.x, mid - 2}, {bar.x + std::max(2.f, w * shown), mid + 2},
                              s.is_optimal ? theme::ink : theme::gray(120));
            ui::SetCursorPosX(ui::GetCursorPosX() + w + 8);
        }
        ui::Text("%5.1f%%", 100 * s.probability);
        ui::TableNextColumn();
        ui::Text("%.0f", s.cut_value);
        if (s.is_optimal) {
            ui::SameLine(0, 8);
            ui::TextDisabled("best");
        }
        ui::PopID();
    }
    ui::PopFont();
    ui::EndTable();
}

}  // namespace

void AppState::init_qaoa() {
    qaoa_opt_config.kind = qsim::OptimizerKind::Adam;
    qaoa_opt_config.learning_rate = 0.08;
    qaoa_opt_config.max_iterations = 80;
    qaoa_opt_config.use_parameter_shift = true;
    sync_qaoa_graph();
}

void AppState::sync_qaoa_graph() {
    switch (qaoa_graph_preset) {
        case QAOAGraphPreset::Triangle:
            qaoa_graph = qsim::MaxCutGraph::triangle();
            break;
        case QAOAGraphPreset::Cycle4:
            qaoa_graph = qsim::MaxCutGraph::cycle4();
            break;
        case QAOAGraphPreset::Bowtie5:
            qaoa_graph = qsim::MaxCutGraph::bowtie5();
            break;
        case QAOAGraphPreset::Regular6:
            qaoa_graph = qsim::MaxCutGraph::regular6();
            break;
        case QAOAGraphPreset::Custom:
            break;
    }

    qaoa_experiment = std::make_unique<qsim::QAOAExperiment>(qaoa_graph, qaoa_layers);
    qaoa_experiment->set_shots(qaoa_shot_mode ? qaoa_shots : 0);
    reset_qaoa_session();
}

void AppState::reset_qaoa_session() {
    if (!qaoa_experiment) return;
    qaoa_experiment->set_shots(qaoa_shot_mode ? qaoa_shots : 0);
    qaoa_session = qaoa_experiment->create_session(qaoa_opt_config);
    qaoa_auto_running = false;
    qaoa_landscape_dirty = true;
    update_qaoa_landscape();
}

void AppState::update_qaoa_landscape() {
    if (!qaoa_experiment || !qaoa_session) return;
    qaoa_landscape = qaoa_experiment->compute_2d_landscape(25, gamma_max, beta_max);
    qaoa_landscape_dirty = false;
}

void AppState::push_qaoa_to_editor() {
    if (!qaoa_experiment || !qaoa_session) return;
    replace_circuit(qaoa_experiment->build_current_circuit(qaoa_session->best_params()), "Optimized QAOA");
    current_tab = AppTab::CircuitEditor;
    status_message = "Opened the best QAOA circuit.";
}

void draw_qaoa_studio(AppState& app) {
    if (!app.qaoa_experiment || !app.qaoa_session) app.init_qaoa();
    double max_cut = 0;
    Solutions solutions;
    kit::studio(
        "qaoa",
        {.setup = [&] {
             kit::caption("How this works");
             ui::PushTextWrapPos(0);
             ui::TextWrapped("Splits the graph so as many edges as possible run between the two groups. The optimizer turns the angles until the cut stops rising.");
             ui::PopTextWrapPos();
             kit::divide();
             setup(app);
         },
         .head =
             [&] {
                 max_cut = app.qaoa_graph.max_cut_exact();
                 head(app, max_cut);
                 solutions = app.qaoa_experiment->rank_solutions(app.qaoa_session->best_params(), 8);
                 if (previewed_partition >= 1 << app.qaoa_graph.num_nodes()) previewed_partition = -1;
             },
         .views = {[&] {
                       graph(app, previewed_partition >= 0 ? previewed_partition
                                  : solutions.empty()      ? 0
                                                           : solutions[0].bitstring);
                   },
                   [&] {
                       kit::title("Landscape", app.qaoa_layers > 1 ? "First layer" : nullptr);
                       const char* gamma = kit::symbol(0x3B3, "\xCE\xB3", "gamma");
                       const char* beta = kit::symbol(0x3B2, "\xCE\xB2", "beta");
                       kit::heatmap(app.qaoa_landscape, {gamma, 0, gamma_max, 0}, {beta, 0, beta_max, 1},
                                    app.qaoa_session->history(), false, "Cut", ui::GetContentRegionAvail());
                   },
                   [&] {
                       kit::title("Expected cut");
                       kit::convergence(app.qaoa_session->history(), -1, max_cut, "Best possible",
                                        kit::range(app.qaoa_landscape), ui::GetContentRegionAvail());
                   },
                   [&] { partitions(app, solutions); }}});
}
