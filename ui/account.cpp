#include "account.hpp"
#include "app.hpp"
#include "widgets.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>

namespace fs = std::filesystem;
namespace ui = ImGui;

namespace {

constexpr float form_width = 330;

using Buffer = std::array<char, 128>;

struct Form {
    bool sign_up = false;
    bool show_password = false;
    bool focus = true;
    Buffer name{}, password{};
    std::string message;
} form;

struct Saved {
    std::string name, detail;
    fs::path path;
    fs::file_time_type changed;
};
std::vector<Saved> saved;
Buffer circuit_name{};
std::string circuits_message;
fs::path confirm_delete;

std::string trimmed(const Buffer& buffer) {
    std::string_view text = buffer.data();
    while (!text.empty() && text.front() == ' ') text.remove_prefix(1);
    while (!text.empty() && text.back() == ' ') text.remove_suffix(1);
    return std::string(text);
}

bool field(const char* label, Buffer& buffer, ImGuiInputTextFlags flags = 0) {
    kit::caption(label);
    ui::SetNextItemWidth(form_width);
    ui::PushID(label);
    const bool enter =
        ui::InputText("##field", buffer.data(), buffer.size(), flags | ImGuiInputTextFlags_EnterReturnsTrue);
    ui::PopID();
    return enter;
}

void begin_dialog(ImVec2 padding) {
    ui::SetNextWindowPos(ui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, {.5f, .5f});
    ui::PushStyleVar(ImGuiStyleVar_WindowPadding, padding);
}

// Settings and circuits follow the profile. The circuit on screen stays open.
void switched_profile(AppState& app, bool created) {
    save_code(app);
    AppSettings::profile_dir = app.profiles.dir();
    if (created) {
        app.settings.recent_files.clear();
        app.settings.save();
    } else {
        app.settings = {};
        app.settings.load();
        load_code(app);
    }
    app.apply_settings();
    app.sync_simulator();
}

void account_form(AppState& app) {
    const int now = form.sign_up;
    if (const int next = kit::tabs(2, {"Log in", "Sign up"}, now, 28); next != now) {
        form.sign_up = next;
        form.message.clear();
        form.focus = true;
    }
    ui::Dummy({form_width, 4});
    if (form.focus) {
        ui::SetKeyboardFocusHere();
        form.focus = false;
    }
    bool submit = field("Name", form.name);
    submit |= field("Password", form.password, form.show_password ? 0 : ImGuiInputTextFlags_Password);
    ui::PushStyleVar(ImGuiStyleVar_FramePadding, {3, 3});
    ui::Checkbox("Show password", &form.show_password);
    ui::PopStyleVar();
    ui::Dummy({0, 2});

    const std::string name = trimmed(form.name), password = form.password.data();
    const bool ready = !name.empty() && !password.empty();
    ui::BeginDisabled(!ready);
    submit |= kit::action(form.sign_up ? "Create profile" : "Log in", true, {form_width, 32});
    ui::EndDisabled();
    if (submit && ready) {
        app.persist_settings(app.settings.window_width, app.settings.window_height);
        const bool created = form.sign_up;
        form.message = created ? app.profiles.sign_up(name, password) : app.profiles.log_in(name, password);
        if (form.message.empty()) {
            switched_profile(app, created);
            app.status_message = "Logged in as " + app.profiles.name() + ".";
            app.show_account = false;
        }
    }
    const char* note = form.sign_up ? "Profiles stay on this computer. There is no password reset, so pick one "
                                      "you will remember."
                                    : "QForge works without a profile.";
    ui::PushTextWrapPos(ui::GetCursorPosX() + form_width);
    if (!form.message.empty()) ui::TextUnformatted(form.message.c_str());
    kit::caption(note);
    ui::PopTextWrapPos();
}

void refresh_circuits() {
    saved.clear();
    std::error_code error;
    for (const auto& entry : fs::directory_iterator(AppSettings::user_presets_dir(), error)) {
        if (entry.path().extension() != ".json") continue;
        try {
            const auto circuit = qsim::load_circuit_file(entry.path().string()).circuit;
            auto name = entry.path().stem().string();
            std::replace(name.begin(), name.end(), '_', ' ');
            saved.push_back({name,
                             std::to_string(circuit.num_qubits) + " qubits, " +
                                 std::to_string(circuit.gate_count()) + " gates",
                             entry.path(), entry.last_write_time(error)});
        } catch (const std::exception&) {
            // Not a circuit file.
        }
    }
    std::sort(saved.begin(), saved.end(), [](const Saved& a, const Saved& b) { return a.changed > b.changed; });
}

void my_circuits(AppState& app) {
    kit::caption("Save the open circuit as");
    const float button = 86;
    ui::SetNextItemWidth(ui::GetContentRegionAvail().x - button - 8);
    bool save = ui::InputText("##name", circuit_name.data(), 61, ImGuiInputTextFlags_EnterReturnsTrue);
    const std::string name = trimmed(circuit_name);
    std::error_code ignored;
    ui::SameLine(0, 8);
    ui::BeginDisabled(name.empty());
    save |= kit::action(!name.empty() && fs::exists(user_preset_path(name), ignored) ? "Replace" : "Save", true,
                        {button, 0});
    ui::EndDisabled();
    if (save && !name.empty()) {
        app.save_user_preset(name, app.circuit_description);
        circuits_message = std::exchange(app.status_message, {});
        app.circuit_name = name;
        refresh_circuits();
    }
    kit::divide();

    const float foot = ui::GetFrameHeight() + 8;
    if (saved.empty()) {
        ui::BeginChild("empty", {0, -foot});
        kit::caption("Nothing saved yet.");
        ui::EndChild();
    } else if (ui::BeginTable("circuits", 3, ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerH, {0, -foot})) {
        ui::TableSetupScrollFreeze(0, 1);
        ui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
        ui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, 140);
        ui::TableSetupColumn("##actions", ImGuiTableColumnFlags_WidthFixed, 148);
        ui::PushStyleColor(ImGuiCol_Text, theme::muted);
        ui::TableHeadersRow();
        ui::PopStyleColor();
        bool changed = false;
        for (const auto& circuit : saved) {
            ui::PushID(circuit.path.string().c_str());
            ui::TableNextRow();
            ui::TableNextColumn();
            ui::AlignTextToFramePadding();
            ui::TextUnformatted(circuit.name.c_str());
            ui::TableNextColumn();
            ui::AlignTextToFramePadding();
            kit::caption(circuit.detail.c_str());
            ui::TableNextColumn();
            if (ui::Button("Open")) {
                if (app.try_load_circuit_file(circuit.path.string())) {
                    app.circuit_name = circuit.name;
                    app.show_my_circuits = false;
                } else
                    circuits_message = std::exchange(app.status_message, {});
            }
            ui::SameLine(0, 6);
            const bool sure = confirm_delete == circuit.path;
            if (ui::Button(sure ? "Sure?" : "Delete", {72, 0})) {
                if (sure) {
                    circuits_message = fs::remove(circuit.path, ignored) ? "Deleted " + circuit.name + "."
                                                                         : "Couldn't delete " + circuit.name + ".";
                    changed = true;
                }
                confirm_delete = sure ? fs::path{} : circuit.path;
            }
            ui::PopID();
        }
        ui::EndTable();
        if (changed) refresh_circuits();
    }
    ui::AlignTextToFramePadding();
    const std::string owner = app.profiles.signed_in() ? app.profiles.name() : "Not logged in";
    kit::caption(circuits_message.empty() ? owner.c_str() : circuits_message.c_str());
    kit::align_right(kit::button_width("Close"));
    if (ui::Button("Close")) app.show_my_circuits = false;
}

std::string button_label(const AppState& app) {
    const auto& name = app.profiles.name();
    if (name.empty()) return "Log in";
    return name.size() > 10 ? name.substr(0, 9) + "..." : name;
}

}  // namespace

void open_account(AppState& app) {
    form = {};
    form.sign_up = !app.profiles.any();
    app.show_account = true;
}

void open_my_circuits(AppState& app) {
    std::snprintf(circuit_name.data(), 61, "%s", app.circuit_name.c_str());
    circuits_message.clear();
    confirm_delete.clear();
    refresh_circuits();
    app.show_my_circuits = true;
}

float account_button_width(const AppState& app) { return kit::button_width(button_label(app).c_str()) + 6; }

void account_button(AppState& app) {
    ui::SameLine(0, 6);
    if (ui::Button((button_label(app) + "###account").c_str())) {
        if (app.profiles.signed_in())
            ui::OpenPopup("account menu");
        else
            open_account(app);
    }
    ui::SetNextWindowPos({ui::GetItemRectMax().x, ui::GetItemRectMax().y + 4}, ImGuiCond_Always, {1, 0});
    if (!ui::BeginPopup("account menu")) return;
    kit::caption(app.profiles.name().c_str());
    ui::Separator();
    if (ui::MenuItem("My circuits...")) open_my_circuits(app);
    if (ui::MenuItem("Log out")) {
        app.persist_settings(app.settings.window_width, app.settings.window_height);
        app.profiles.log_out();
        switched_profile(app, false);
        app.status_message = "Logged out.";
    }
    ui::EndPopup();
}

void draw_account(AppState& app) {
    if (app.show_account && !ui::IsPopupOpen("Profile")) ui::OpenPopup("Profile");
    begin_dialog({24, 18});
    const bool form_open = ui::BeginPopupModal("Profile", &app.show_account, ImGuiWindowFlags_AlwaysAutoResize);
    ui::PopStyleVar();
    if (form_open) {
        account_form(app);
        ui::EndPopup();
    }
    if (!app.show_account) form.password.fill(0);

    if (app.show_my_circuits && !ui::IsPopupOpen("My circuits")) ui::OpenPopup("My circuits");
    ui::SetNextWindowSize({560, std::clamp(204 + 38 * static_cast<float>(saved.size()), 232.f, 470.f)});
    begin_dialog({18, 14});
    const bool circuits_open = ui::BeginPopupModal("My circuits", &app.show_my_circuits, ImGuiWindowFlags_NoResize);
    ui::PopStyleVar();
    if (circuits_open) {
        my_circuits(app);
        ui::EndPopup();
    }
}
