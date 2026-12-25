#pragma once

#include "imgui.h"
#include "qsim/circuit.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

struct AppSettings {
    bool show_zero_states = false;
    bool show_amplitudes = false;
    bool auto_run_on_edit = true;
    bool collapse_on_measure = false;
    double gate_error = 0;
    int initial_state = 0;
    int shot_count = 1024;
    bool light_mode = false;
    int window_width = 1240;
    int window_height = 810;
    std::vector<std::string> recent_files;
    std::string python_path;  // empty finds one automatically

    static inline std::filesystem::path profile_dir;  // empty when logged out
    static std::filesystem::path config_dir();
    static std::filesystem::path user_presets_dir();
    static std::filesystem::path settings_path();
    void load();
    void save() const;
    void add_recent_file(const std::string& path);
    void ensure_dirs() const;
};

struct GLFWwindow;

std::string resource_dir();
std::string resolve_presets_dir(int argc, char** argv);
bool export_app_icon_png(const std::string& path, int size = 128);
void setup_linux_desktop_integration();
void set_window_icon(GLFWwindow* window);
void draw_logo(ImDrawList* dl, ImVec2 center, float width, ImU32 color);

void set_window_appearance(bool light);  // native title bar, macOS only
void open_external_url(const char* url);
std::optional<std::string> native_open_file_dialog(const char* title = "Open Circuit JSON",
                                                   const char* filter = "JSON (*.json)|*.json");
std::optional<std::string> native_save_file_dialog(const char* title = "Save Circuit JSON",
                                                   const char* default_name = "circuit.json",
                                                   const char* filter = "JSON (*.json)|*.json");
std::optional<std::string> native_open_qasm_dialog();
std::optional<std::string> native_save_qasm_dialog();
std::optional<std::string> native_save_png_dialog();

std::vector<std::uint8_t> render_circuit_rgba(const qsim::Circuit& circuit, int min_columns,
                                              int& out_w, int& out_h);
bool write_png_file(const std::string& path, int w, int h, const std::vector<std::uint8_t>& rgba);
