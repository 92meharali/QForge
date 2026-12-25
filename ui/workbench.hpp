#pragma once

struct AppState;
struct GLFWwindow;

void setup_workbench();
void draw_workbench(AppState& app, GLFWwindow* window);
bool workbench_animating();
void set_theme(bool light);  // call between frames
