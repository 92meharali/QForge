#include "examples.hpp"
#include "app.hpp"
#include "gate_art.hpp"
#include "widgets.hpp"

#include <string>

namespace ui = ImGui;

namespace {
constexpr float gap = 12;
constexpr float card_height = 144;
constexpr float preview_height = 90;

// Cards show the first sentence. The rest appears on hover.
std::string first_sentence(const std::string& text) {
    const auto end = text.find(". ");
    return end == std::string::npos ? text : text.substr(0, end + 1);
}

enum class Pick { None, Open, Guide };

Pick card(const PresetEntry& entry, ImVec2 size) {
    const ImVec2 at = ui::GetCursorScreenPos(), end{at.x + size.x, at.y + size.y};
    ui::SetNextItemAllowOverlap();
    Pick pick = ui::InvisibleButton("card", size) ? Pick::Open : Pick::None;
    const bool hot = ui::IsItemHovered() || (ui::IsItemFocused() && ui::GetIO().NavVisible);
    if (entry.description != first_sentence(entry.description) && ui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
        ui::BeginTooltip();
        ui::PushTextWrapPos(320);
        ui::TextUnformatted(entry.description.c_str());
        ui::PopTextWrapPos();
        ui::EndTooltip();
    }
    if (!ui::IsRectVisible(at, end)) return pick;
    auto* dl = ui::GetWindowDrawList();
    dl->AddRect(at, end, hot ? theme::ink : theme::line, 4, 0, hot ? 1.5f : 1.f);
    dl->PushClipRect({at.x + 1, at.y + 1}, {end.x - 1, end.y - 1}, true);
    art::circuit(dl, entry.circuit, {at.x + 14, at.y + 10}, {size.x - 28, preview_height - 16});
    dl->AddText({at.x + 14, at.y + preview_height}, theme::ink, entry.title.c_str());
    dl->AddText(ui::GetFont(), 14, {at.x + 14, at.y + preview_height + 21}, theme::muted,
                first_sentence(entry.description).c_str(), nullptr, size.x - 28);
    dl->PopClipRect();
    const float w = kit::button_width("Guide");
    ui::SetCursorScreenPos({end.x - w - 12, at.y + preview_height - 5});
    ui::PushStyleColor(ImGuiCol_Button, theme::paper);
    if (ui::Button("Guide", {w, 26})) pick = Pick::Guide;
    ui::PopStyleColor();
    // The grid lays out from the card, not from the button inside it.
    ui::SetCursorScreenPos(at);
    ui::Dummy(size);
    return pick;
}
}  // namespace

void draw_examples(AppState& app) {
    static std::vector<PresetEntry> entries;
    static ImGuiTextFilter search;
    static int group = 0;
    if (app.show_preset_browser && !ui::IsPopupOpen("Examples")) {
        entries = app.list_all_presets();
        search.Clear();
        ui::OpenPopup("Examples");
    }
    const ImVec2 screen = ui::GetMainViewport()->WorkSize;
    ui::SetNextWindowPos(ui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, {.5f, .5f});
    ui::SetNextWindowSize({std::min(980.f, screen.x - 60), std::min(680.f, screen.y - 60)}, ImGuiCond_Appearing);
    ui::PushStyleVar(ImGuiStyleVar_WindowPadding, {18, 14});
    const bool open = ui::BeginPopupModal("Examples", &app.show_preset_browser);
    ui::PopStyleVar();
    if (!open) return;

    const char* groups[] = {"", "Basics", "Algorithms", "Research"};
    group = kit::tabs(3, {"All", "Basics", "Algorithms", "Research", "Mine"}, group, 28);
    kit::align_right(180);
    ui::SetNextItemWidth(180);
    if (ui::InputTextWithHint("##search", "Search", search.InputBuf, IM_ARRAYSIZE(search.InputBuf))) search.Build();
    ui::Dummy({0, 2});

    ui::BeginChild("cards");
    const float full = ui::GetContentRegionAvail().x;
    const int columns = std::max(1, static_cast<int>((full + gap) / (230 + gap)));
    const float width = std::floor((full - gap * static_cast<float>(columns - 1)) / static_cast<float>(columns));
    ui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {gap, gap});
    int shown = 0;
    for (const auto& entry : entries) {
        if (group == 4 ? !entry.user_preset : group && (entry.user_preset || entry.category != groups[group])) continue;
        if (!search.PassFilter((entry.title + " " + entry.name + " " + entry.description).c_str())) continue;
        if (shown++ % columns) ui::SameLine();
        ui::PushID(entry.path.c_str());
        if (const Pick pick = card(entry, {width, card_height}); pick != Pick::None) {
            if (app.try_load_circuit_file(entry.path) && pick == Pick::Guide) app.start_guide();
            app.show_preset_browser = false;
        }
        ui::PopID();
    }
    ui::PopStyleVar();
    if (!shown) kit::caption(group == 4 && !search.IsActive() ? "Circuits you save appear here." : "No matches.");
    ui::EndChild();
    ui::EndPopup();
}
