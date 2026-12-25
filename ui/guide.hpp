#pragma once

struct AppState;

// Walks through the open circuit one gate at a time, then measures it.
// Stage 0 is the introduction, 1 to n are the gates and n + 1 is the measurement.
void draw_guide(AppState& app);
void guide_keys(AppState& app);
// The dialog for the Gemini key that writes guides for your own circuits.
void draw_guide_key(AppState& app);
