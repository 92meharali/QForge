#pragma once

#include "runner.hpp"

#include <memory>
#include <string>
#include <vector>

struct AppState;

// The Code tab: Qiskit or PennyLane on the left, the circuit it makes on the right.
struct CodeState {
    // One per library. Text the user wrote is kept until they replace it, the rest follows the circuit.
    struct Page {
        std::string text;
        bool own = false;      // written or changed by the user
        std::string set_aside;  // the user's text while the circuit's code is shown
        std::string circuit;   // the circuit this text stands for, empty when it hasn't run
        std::string error;
        int line = 0;
        bool missing = false;
        std::vector<std::string> packages;  // what the code needs that isn't installed
        std::string note, version, output;
    };
    Page pages[2];
    int library = 0;
    std::shared_ptr<runner::Job> job;
    bool show_python = false;

    Page& page() { return pages[library]; }
};

void draw_code(AppState& app);
void draw_knobs(AppState& app);  // a slider for every open parameter
void check_code(AppState& app);  // picks up a finished run, once per frame
void load_code(AppState& app);
void save_code(const AppState& app);
void stop_code(AppState& app);  // before the app closes
