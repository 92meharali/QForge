#pragma once

struct AppState;

void open_account(AppState& app);
void open_my_circuits(AppState& app);

float account_button_width(const AppState& app);
void account_button(AppState& app);
void draw_account(AppState& app);  // the open dialog, once per frame
