#include "widgets.hpp"
#include "util.hpp"

#include <cstdio>
#include <filesystem>

namespace ui = ImGui;
using namespace theme;

namespace kit {
ImFont *mono, *reading, *heading, *big;
float azimuth = .68f;
bool easing = false;
float choice_height = 26;

namespace {
ImGuiStorage eased;

void dashed(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 c, float width = 1) {
    const float dx = b.x - a.x, dy = b.y - a.y, length = std::hypot(dx, dy);
    for (float s = 0; s < length; s += 7) {
        const float e = std::min(s + 4, length);
        dl->AddLine({a.x + dx * s / length, a.y + dy * s / length}, {a.x + dx * e / length, a.y + dy * e / length},
                    c, width);
    }
}

std::string fixed(const char* format, double value) {
    char out[48];
    std::snprintf(out, sizeof(out), format, value);
    return out;
}
}  // namespace

float ease(ImGuiID key, float target, float initial, float epsilon) {
    float& value = *eased.GetFloatRef(key, initial);
    const float delta = target - value;
    if (std::abs(delta) <= epsilon)
        value = target;
    else {
        value += delta * (1 - std::exp(-16 * std::min(ui::GetIO().DeltaTime, .034f)));
        easing = true;
    }
    return value;
}

void load_fonts() {
    auto& io = ui::GetIO();
    ImFontConfig cfg;
    cfg.RasterizerDensity = 2;
    static const ImWchar glyphs[] = {0x20, 0xFF, 0x370, 0x3FF, 0x2010, 0x2026, 0x27E8, 0x27E9, 0};
    // Prefer the system typeface on macOS and fall back to the bundled fonts elsewhere.
    auto font = [&]([[maybe_unused]] const char* system, const char* bundled, float size) {
        std::vector<std::filesystem::path> paths;
#ifdef __APPLE__
        paths.push_back(std::filesystem::path("/System/Library/Fonts") / system);
#endif
        paths.push_back(std::filesystem::path(resource_dir()) / bundled);
        for (const auto& path : paths)
            if (std::filesystem::is_regular_file(path))
                if (auto* f = io.Fonts->AddFontFromFileTTF(path.string().c_str(), size, &cfg, glyphs)) return f;
        return io.Fonts->AddFontDefault();
    };
    io.FontDefault = font("SFNS.ttf", "Roboto-Medium.ttf", 16);
    mono = font("SFNSMono.ttf", "Cousine-Regular.ttf", 15);
    reading = font("SFNS.ttf", "Roboto-Medium.ttf", 18);
    heading = font("SFNS.ttf", "Roboto-Medium.ttf", 22);
    big = font("SFNS.ttf", "Roboto-Medium.ttf", 29);
}

ImVec4 color(ImU32 c) { return ui::ColorConvertU32ToFloat4(c); }

const char* symbol(ImWchar code, const char* utf8, const char* plain) {
    return ui::GetFont()->FindGlyphNoFallback(code) ? utf8 : plain;
}

const char* pi() { return symbol(0x3C0, "\xCF\x80", "pi"); }
const char* theta() { return symbol(0x3B8, "\xCE\xB8", "theta"); }

std::string ket(std::string label) {
    if (!label.empty() && label.back() == '>') {
        label.pop_back();
        label += symbol(0x27E9, "\xE2\x9F\xA9", ">");
    }
    return label;
}

std::string angle_text(double radians) {
    const double turns = radians / std::numbers::pi;
    if (std::abs(turns) < 1e-5) return "0";
    for (int d : {1, 2, 3, 4, 6, 8}) {
        const int n = static_cast<int>(std::lround(turns * d));
        if (n == 0 || std::abs(turns * d - n) > 1e-4) continue;
        std::string out = n < 0 ? "-" : "";
        if (std::abs(n) != 1) out += std::to_string(std::abs(n));
        out += pi();
        return d == 1 ? out : out + "/" + std::to_string(d);
    }
    return fixed("%.2f", radians);
}

void hline(ImVec2 from, float width) {
    ui::GetWindowDrawList()->AddRectFilled(from, {from.x + width, from.y + 1}, line);
}

void vline(ImVec2 from, float height) {
    ui::GetWindowDrawList()->AddRectFilled(from, {from.x + 1, from.y + height}, line);
}

void divide() {
    ui::Dummy({0, 3});
    hline(ui::GetCursorScreenPos(), ui::GetContentRegionAvail().x);
    ui::Dummy({0, 5});
}

void caption(const char* str) { ui::TextColored(color(muted), "%s", str); }

void title(const char* str, const char* detail) {
    ui::TextUnformatted(str);
    if (detail) {
        ui::SameLine(0, 12);
        caption(detail);
    }
}

void tip(const char* message) {
    if (ui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) ui::SetTooltip("%s", message);
}

bool action(const char* text, bool active, ImVec2 size) {
    if (active) push_selected();
    const bool pressed = ui::Button(text, size);
    if (active) pop_selected();
    return pressed;
}

bool choice(const char* label, bool selected, bool enabled) {
    ui::BeginDisabled(!enabled);
    const ImVec2 at = ui::GetCursorScreenPos();
    const float w = ui::GetContentRegionAvail().x, h = choice_height;
    const bool pressed = ui::InvisibleButton(label, {w, h});
    const bool hot = enabled && (ui::IsItemHovered() || (ui::IsItemFocused() && ui::GetIO().NavVisible));
    auto* dl = ui::GetWindowDrawList();
    if (selected || hot) dl->AddRectFilled(at, {at.x + w, at.y + h}, selected ? gray(30) : fill, 3);
    if (selected) dl->AddRectFilled({at.x, at.y + 7}, {at.x + 2, at.y + h - 7}, ink);
    dl->AddText({at.x + 12, at.y + (h - ui::GetFontSize()) / 2},
                !enabled ? dim : selected || hot ? ink : gray(178), label);
    ui::SetCursorScreenPos({at.x, at.y + h + 2});
    ui::EndDisabled();
    return pressed;
}

bool theme_button() {
    const ImVec2 at = ui::GetCursorScreenPos();
    const float side = ui::GetFrameHeight();
    const bool pressed = ui::Button("##theme", {side, side});
    const ImU32 back = ui::IsItemActive() ? gray(56) : ui::IsItemHovered() ? gray(38) : paper;
    auto* dl = ui::GetWindowDrawList();
    const ImVec2 mid{at.x + side / 2, at.y + side / 2};
    // Shows the theme a click switches to.
    if (light) {
        dl->AddCircleFilled(mid, 6, ink, 32);
        dl->AddCircleFilled({mid.x + 3.5f, mid.y - 2.5f}, 5, back, 32);
    } else {
        dl->AddCircleFilled(mid, 3.5f, ink, 24);
        for (int i = 0; i < 8; ++i) {
            const float x = std::cos(i * tau / 8), y = std::sin(i * tau / 8);
            dl->AddLine({mid.x + 5.5f * x, mid.y + 5.5f * y}, {mid.x + 7.5f * x, mid.y + 7.5f * y}, ink, 1.5f);
        }
    }
    tip(light ? "Switch to dark mode" : "Switch to light mode");
    return pressed;
}

bool wizard(const char* name, const char* detail, bool enabled, bool on, ImVec2 size) {
    const ImVec2 at = ui::GetCursorScreenPos();
    ui::BeginDisabled(!enabled);
    const bool pressed = ui::InvisibleButton(name, size);
    const bool hot = enabled && (ui::IsItemHovered() || (ui::IsItemFocused() && ui::GetIO().NavVisible));
    ui::EndDisabled();

    constexpr float s = 1.15f;  // everything below is drawn in units of this
    const float time = static_cast<float>(std::fmod(ui::GetTime(), 3600.));
    const float lift = ease(EaseGuide + 1, hot ? 1.f : 0.f, 0);
    const float bob = enabled ? std::sin(time * 1.8f) * 1.2f : 0;
    const ImVec2 mid{at.x + 19 * s, at.y + size.y / 2 + 8.5f * s + bob - 1.5f * lift};
    const ImU32 body = enabled ? ink : gray(96);
    auto* dl = ui::GetWindowDrawList();
    dl->AddCircleFilled(mid, 13 * s, body, 48);

    // The eyes follow the mouse and blink now and then.
    float dx = 0, dy = 0;
    if (enabled && ui::IsMousePosValid()) {
        const ImVec2 mouse = ui::GetIO().MousePos;
        const float x = mouse.x - mid.x, y = mouse.y - mid.y, reach = std::max(60.f, std::hypot(x, y));
        dx = 3 * x / reach;
        dy = 2 * y / reach;
    }
    dx = ease(EaseGuide + 2, dx, dx, .05f);
    dy = ease(EaseGuide + 3, dy, dy, .05f);
    const float blink = std::fmod(time, 4.3f);
    const float open = !enabled ? 0 : blink < .16f ? std::abs(blink / .08f - 1) : 1;
    for (float side : {-4.2f, 4.2f}) {
        const ImVec2 eye{mid.x + (side + dx) * s, mid.y + (3 + dy) * s};
        const float w = (1.5f + .7f * (1 - open)) * s, h = std::max(.7f, 3.1f * open) * s;
        dl->AddRectFilled({eye.x - w, eye.y - h}, {eye.x + w, eye.y + h}, paper, std::min(w, h));
    }

    // The cap tips when the mouse is over it. Its points are measured from the middle of the brim.
    const float tilt = -.16f - .14f * lift, ca = std::cos(tilt), sa = std::sin(tilt);
    auto place = [&](float x, float y) {
        return ImVec2{mid.x + s * (x * ca - y * sa), mid.y + s * (x * sa + y * ca - 7.5f - 1.5f * lift)};
    };
    auto brim = [&](float rx, float ry, ImU32 c) {
        ImVec2 points[40];
        for (int i = 0; i < 40; ++i) points[i] = place(rx * std::cos(i * tau / 40), ry * std::sin(i * tau / 40));
        dl->AddConvexPolyFilled(points, 40, c);
    };
    brim(18.5f, 5, paper);
    brim(17, 3.4f, body);
    constexpr int parts = 14;
    ImVec2 edge[2 * parts + 2];
    for (int i = 0; i <= parts; ++i) {
        const float t = static_cast<float>(i) / parts, half = 9.5f * std::pow(1 - t, .85f) + .5f;
        const float x = 8 * t * t * t, y = -23 * t + 3 * t * t * t;
        edge[i] = place(x - half, y);
        edge[2 * parts + 1 - i] = place(x + half, y);
    }
    // Filled in slices because the bent tip makes the outline concave. The line around it smooths the edge.
    const auto flags = dl->Flags;
    dl->Flags &= ~ImDrawListFlags_AntiAliasedFill;
    for (int i = 0; i < parts; ++i)
        dl->AddQuadFilled(edge[i], edge[i + 1], edge[2 * parts - i], edge[2 * parts + 1 - i], body);
    dl->Flags = flags;
    dl->AddPolyline(edge, 2 * parts + 2, body, ImDrawFlags_Closed, 1);

    auto star = [&](ImVec2 c, float r, ImU32 shade) {
        const float in = r * .26f;
        const ImVec2 tall[] = {{c.x, c.y - r}, {c.x + in, c.y}, {c.x, c.y + r}, {c.x - in, c.y}};
        const ImVec2 wide[] = {{c.x - r, c.y}, {c.x, c.y - in}, {c.x + r, c.y}, {c.x, c.y + in}};
        dl->AddConvexPolyFilled(tall, 4, shade);
        dl->AddConvexPolyFilled(wide, 4, shade);
    };
    star(place(.3f, -8), 4.2f * s, paper);
    const float magic = ease(EaseGuide + 4, on || hot ? 1.f : 0.f, on ? 1.f : 0.f);
    const ImVec2 sparks[] = {{-15, -13}, {17, -11}, {-8, -23}};
    for (int i = 0; i < 3 && magic > 0; ++i) {
        const float glow = .55f + .45f * std::sin(time * 3 + 2.1f * i);
        star(place(sparks[i].x, sparks[i].y), (i == 0 ? 4.f : 3.f) * s * magic * glow, ink);
    }

    const float x = at.x + 40 * s + 8, y = at.y + size.y / 2;
    dl->AddText({x, y - 18}, !enabled ? muted : on || hot ? ink : theme::text, name);
    dl->AddText(ui::GetFont(), 14, {x, y + 2}, muted, detail);
    return pressed;
}

float button_width(const char* text) { return ui::CalcTextSize(text).x + 2 * ui::GetStyle().FramePadding.x; }

void align_right(float width) { ui::SameLine(ui::GetWindowContentRegionMax().x - width); }

void corner(float width, float title_height) {
    const ImVec2 at = ui::GetWindowPos();
    ui::SetCursorScreenPos({at.x + ui::GetWindowContentRegionMax().x - width,
                            at.y + pane_padding.y + (title_height - ui::GetFrameHeight()) / 2});
}

bool combo(const char* id, const char* preview) {
    auto* dl = ui::GetWindowDrawList();
    const ImVec2 at = ui::GetCursorScreenPos();
    const float x = at.x + ui::CalcItemWidth() - 14, y = at.y + ui::GetFrameHeight() / 2;
    const bool open = ui::BeginCombo(id, preview, ImGuiComboFlags_NoArrowButton);
    const ImVec2 chevron[] = {{x - 4, y - 2}, {x, y + 2}, {x + 4, y - 2}};
    dl->AddPolyline(chevron, 3, open ? ink : muted, 0, 1.5f);
    return open;
}

void area(ImDrawList* dl, ImVec2 from, ImVec2 to, float floor, ImU32 c) {
    // Antialiased edges would overlap between slices and show as stripes.
    const auto flags = dl->Flags;
    dl->Flags &= ~ImDrawListFlags_AntiAliasedFill;
    dl->AddQuadFilled(from, to, {to.x, floor}, {from.x, floor}, c);
    dl->Flags = flags;
}

int tabs(ImGuiID id, std::initializer_list<const char*> labels, int current, float h) {
    const ImVec2 origin = ui::GetCursorScreenPos();
    const int shown = current;
    auto* dl = ui::GetWindowDrawList();
    float x = 0, w = 0;
    int i = 0;
    ui::PushID(static_cast<int>(id));
    for (const char* label : labels) {
        if (i) ui::SameLine(0, 24);
        const ImVec2 at = ui::GetCursorScreenPos(), size = ui::CalcTextSize(label);
        if (ui::InvisibleButton(label, {size.x, h})) current = i;
        const bool lit = i == shown || ui::IsItemHovered() || (ui::IsItemFocused() && ui::GetIO().NavVisible);
        dl->AddText({at.x, at.y + (h - size.y) / 2}, lit ? ink : muted, label);
        if (i++ == shown) {
            x = at.x - origin.x;
            w = size.x;
        }
    }
    ui::PopID();
    const float left = origin.x + ease(EaseTab + 2 * id, x, x, .2f);
    dl->AddRectFilled({left, origin.y + h - 1}, {left + ease(EaseTab + 2 * id + 1, w, w, .2f), origin.y + h + 1},
                      ink);
    return current;
}

void studio(const char* id, const Studio& parts) {
    constexpr float sidebar = 240, head = 124;
    ui::PushID(id);
    const ImVec2 origin = ui::GetCursorScreenPos(), size = ui::GetContentRegionAvail();
    // Lists stretch on tall windows instead of leaving the column half empty.
    choice_height = std::clamp(std::floor((size.y - 260) / 12), 26.f, 36.f);
    pane("setup", origin, {sidebar, size.y}, parts.setup);
    vline({origin.x + sidebar, origin.y}, size.y);
    ui::SetCursorScreenPos({origin.x + sidebar + 1, origin.y});
    ui::BeginChild("workspace", {size.x - sidebar - 1, size.y});
    const ImVec2 at = ui::GetCursorScreenPos(), room = ui::GetContentRegionAvail();
    pane("head", at, {room.x, head}, parts.head);
    const bool wide = room.x >= 760;
    const float rest = room.y - head - 2;
    const float top = std::max(270.f, parts.strip > 0 ? rest - parts.strip : std::floor(rest * .56f));
    const float bottom = parts.strip > 0 ? parts.strip : std::max(210.f, rest - top);
    const int count = static_cast<int>(parts.views.size());
    const float left = wide ? std::floor(room.x / 2) : room.x;
    float y = at.y + head;
    for (int i = 0; i < count; ++i) {
        const bool second = wide && i % 2;
        const bool alone = !second && i == count - 1;
        const float h = (wide ? i < 2 : i < count - 1) ? top : bottom;
        if (!second) hline({at.x, y++}, room.x);
        const std::string name = "view" + std::to_string(i);
        pane(name.c_str(), {second ? at.x + left + 1 : at.x, y}, {alone ? room.x : second ? room.x - left - 1 : left, h},
             parts.views[i]);
        if (second) vline({at.x + left, y}, h);
        if (!wide || second) y += h;
    }
    ui::EndChild();
    ui::PopID();
}

void metrics(std::initializer_list<Metric> items) {
    const ImVec2 at = ui::GetCursorScreenPos();
    const float full = ui::GetContentRegionAvail().x, w = std::min(280.f, full / static_cast<float>(items.size()));
    auto* dl = ui::GetWindowDrawList();
    float x = at.x;
    for (const auto& item : items) {
        dl->AddText({x, at.y}, muted, item.label);
        dl->AddText(big, big->FontSize, {x, at.y + 18}, item.color, item.value.c_str());
        x += w;
    }
    ui::Dummy({full, 48});
}

std::pair<double, double> range(const Grid& grid) {
    double lo = 1e300, hi = -1e300;
    for (const auto& row : grid)
        for (double v : row) {
            lo = std::min(lo, v);
            hi = std::max(hi, v);
        }
    if (lo > hi) return {0, 1};
    return {lo, hi - lo < 1e-9 ? lo + 1 : hi};
}

void heatmap(const Grid& grid, const Axis& x, const Axis& y, const History& history, bool wrap,
             const char* quantity, ImVec2 size) {
    const ImVec2 at = ui::GetCursorScreenPos();
    auto* dl = ui::GetWindowDrawList();
    ui::InvisibleButton("heatmap", size);
    const bool hover = ui::IsItemHovered();
    if (grid.size() < 2 || grid[0].size() < 2) {
        dl->AddText(at, muted, "A landscape needs at least two parameters.");
        return;
    }
    const auto [lo, hi] = range(grid);
    const int rows = static_cast<int>(grid.size()), cols = static_cast<int>(grid[0].size());
    const ImVec2 p0{at.x + 32, at.y + 4}, p1{at.x + size.x - 72, at.y + size.y - 24};
    auto place = [&](float fx, float fy) {
        return ImVec2{p0.x + (p1.x - p0.x) * fx, p1.y - (p1.y - p0.y) * fy};
    };
    auto level = [&](int r, int c) { return static_cast<float>((grid[r][c] - lo) / (hi - lo)); };
    for (int r = 0; r + 1 < rows; ++r)
        for (int c = 0; c + 1 < cols; ++c) {
            const float x0 = float(c) / (cols - 1), x1 = float(c + 1) / (cols - 1);
            const float y0 = float(r) / (rows - 1), y1 = float(r + 1) / (rows - 1);
            const float bl = level(r, c), br = level(r, c + 1), tl = level(r + 1, c), tr = level(r + 1, c + 1);
            dl->AddRectFilledMultiColor(place(x0, y1), place(x1, y0), heat(tl), heat(tr), heat(br), heat(bl));
            for (int k = 1; k < 8; ++k) {
                const float cut = k / 8.f;
                ImVec2 hits[4];
                int count = 0;
                auto cross = [&](float a, float b, ImVec2 from, ImVec2 to) {
                    if ((a < cut) == (b < cut)) return;
                    const float t = (cut - a) / (b - a);
                    hits[count++] = place(from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t);
                };
                cross(bl, br, {x0, y0}, {x1, y0});
                cross(br, tr, {x1, y0}, {x1, y1});
                cross(tr, tl, {x1, y1}, {x0, y1});
                cross(tl, bl, {x0, y1}, {x0, y0});
                for (int i = 0; i + 1 < count; i += 2) dl->AddLine(hits[i], hits[i + 1], IM_COL32(255, 255, 255, 44));
            }
        }

    // Optimizer path. Periodic axes wrap around instead of sticking to the border.
    auto locate = [&](const qsim::StepRecord& step, ImVec2& out) {
        if (static_cast<std::size_t>(std::max(x.parameter, y.parameter)) >= step.params.size()) return false;
        auto unit = [&](double v, const Axis& axis) {
            const double f = (v - axis.min) / (axis.max - axis.min);
            return static_cast<float>(wrap ? f - std::floor(f) : std::clamp(f, 0., 1.));
        };
        out = {unit(step.params[x.parameter], x), unit(step.params[y.parameter], y)};
        return true;
    };
    for (int pass = 0; pass < 2; ++pass) {
        ImVec2 last, next;
        bool ready = false;
        for (const auto& step : history) {
            if (!locate(step, next)) continue;
            if (ready && std::abs(next.x - last.x) < .5f && std::abs(next.y - last.y) < .5f)
                dl->AddLine(place(last.x, last.y), place(next.x, next.y), pass ? ink : paper, pass ? 2.f : 5.f);
            last = next;
            ready = true;
        }
        if (pass && ready) marker(dl, place(last.x, last.y), 5);
    }

    auto centered = [&](ImVec2 mid, const std::string& str, ImU32 c) {
        const ImVec2 s = ui::CalcTextSize(str.c_str());
        dl->AddText({mid.x - s.x / 2, mid.y - s.y / 2}, c, str.c_str());
    };
    centered({p0.x + 4, p1.y + 14}, angle_text(x.min), muted);
    centered({(p0.x + p1.x) / 2, p1.y + 14}, x.name, text);
    centered({p1.x - 6, p1.y + 14}, angle_text(x.max), muted);
    centered({p0.x - 18, p1.y - 7}, angle_text(y.min), muted);
    centered({p0.x - 18, (p0.y + p1.y) / 2}, y.name, text);
    centered({p0.x - 18, p0.y + 7}, angle_text(y.max), muted);

    const float bar = p1.x + 14;
    for (int i = 0; i < 28; ++i) {
        const float a = i / 28.f, b = (i + 1) / 28.f;
        const ImU32 low = heat(a), high = heat(b);
        dl->AddRectFilledMultiColor({bar, place(0, b).y}, {bar + 8, place(0, a).y}, high, high, low, low);
    }
    dl->AddText({bar + 15, p0.y - 1}, muted, fixed("%.2f", hi).c_str());
    dl->AddText({bar + 15, p1.y - 15}, muted, fixed("%.2f", lo).c_str());

    const ImVec2 mouse = ui::GetMousePos();
    if (!hover || mouse.x < p0.x || mouse.x > p1.x || mouse.y < p0.y || mouse.y > p1.y) return;
    const float fx = (mouse.x - p0.x) / (p1.x - p0.x), fy = (p1.y - mouse.y) / (p1.y - p0.y);
    const int c = std::min(static_cast<int>(fx * (cols - 1)), cols - 2);
    const int r = std::min(static_cast<int>(fy * (rows - 1)), rows - 2);
    const double u = fx * (cols - 1) - c, v = fy * (rows - 1) - r;
    const double value = (1 - v) * ((1 - u) * grid[r][c] + u * grid[r][c + 1]) +
                         v * ((1 - u) * grid[r + 1][c] + u * grid[r + 1][c + 1]);
    dl->AddLine({mouse.x, p0.y}, {mouse.x, p1.y}, IM_COL32(255, 255, 255, 110));
    dl->AddLine({p0.x, mouse.y}, {p1.x, mouse.y}, IM_COL32(255, 255, 255, 110));
    ui::SetTooltip("%s %.3f\n%s %.3f\n%s %.3f", x.name.c_str(), x.min + fx * (x.max - x.min), y.name.c_str(),
                   y.min + fy * (y.max - y.min), quantity, value);
}

void convergence(const History& history, double sign, double target, const char* target_name,
                 std::pair<double, double> scale, ImVec2 size) {
    const ImVec2 at = ui::GetCursorScreenPos();
    auto* dl = ui::GetWindowDrawList();
    ui::InvisibleButton("convergence", size);
    const bool hover = ui::IsItemHovered();
    if (history.empty()) {
        const char* hint = "Press Run to start";
        const ImVec2 s = ui::CalcTextSize(hint);
        dl->AddText({at.x + (size.x - s.x) / 2, at.y + (size.y - s.y) / 2}, muted, hint);
        return;
    }
    double lo = target, hi = target;
    for (const auto& step : history) {
        lo = std::min(lo, sign * step.cost);
        hi = std::max(hi, sign * step.cost);
    }
    const double margin = std::max(1e-3, (hi - lo) * .1);
    lo -= margin;
    hi += margin;
    const ImVec2 p0{at.x + 46, at.y + 4}, p1{at.x + size.x - 8, at.y + size.y - 24};
    const int last = static_cast<int>(history.size()) - 1;
    auto place = [&](int i, double v) {
        return ImVec2{p0.x + (p1.x - p0.x) * (last ? float(i) / last : 0),
                      p1.y - (p1.y - p0.y) * static_cast<float>((v - lo) / (hi - lo))};
    };
    auto shade = [&](double v) { return legible(heat(static_cast<float>((v - scale.first) / (scale.second - scale.first)))); };
    for (int i = 0; i <= 3; ++i) {
        const double v = lo + (hi - lo) * i / 3;
        const float y = place(0, v).y;
        dl->AddLine({p0.x, y}, {p1.x, y}, line);
        const auto label = fixed("%.2f", v);
        dl->AddText({p0.x - 9 - ui::CalcTextSize(label.c_str()).x, y - 8}, muted, label.c_str());
    }
    for (int i = 1; i <= last; ++i) {
        const double a = sign * history[i - 1].cost, b = sign * history[i].cost;
        const ImVec2 from = place(i - 1, a), to = place(i, b);
        const ImU32 c = shade((a + b) / 2);
        area(dl, from, to, p1.y, fade(c, 34));
        dl->AddLine(from, to, c, 2.5f);
    }
    const float goal = place(0, target).y;
    dashed(dl, {p0.x, goal}, {p1.x, goal}, ink);
    const auto label = std::string(target_name) + " " + fixed("%.3f", target);
    dl->AddText({p1.x - ui::CalcTextSize(label.c_str()).x, goal + (goal - p0.y > 24 ? -20.f : 4.f)}, text,
                label.c_str());
    dl->AddText({p0.x, p1.y + 6}, muted, std::to_string(history.front().iteration).c_str());
    if (last) {
        const auto end = std::to_string(history.back().iteration);
        dl->AddText({p1.x - ui::CalcTextSize(end.c_str()).x, p1.y + 6}, muted, end.c_str());
    }
    const char* axis = "Iteration";
    dl->AddText({(p0.x + p1.x - ui::CalcTextSize(axis).x) / 2, p1.y + 6}, muted, axis);
    const double current = sign * history.back().cost;
    marker(dl, place(last, current), 5, mix(shade(current), ink, .35f));
    if (!hover || !last) return;
    const float t = (ui::GetMousePos().x - p0.x) / (p1.x - p0.x);
    const int i = std::clamp(static_cast<int>(std::lround(t * last)), 0, last);
    const double v = sign * history[i].cost;
    dl->AddLine({place(i, v).x, p0.y}, {place(i, v).x, p1.y}, dim);
    marker(dl, place(i, v), 4);
    ui::SetTooltip("Iteration %d\n%.5f", history[i].iteration, v);
}

void bloch(ImDrawList* dl, ImVec2 center, float r, const qsim::QubitView& view, ImGuiID key, bool labels) {
    // Orthographic view from slightly above the equator.
    constexpr float up = .36f, across = .933f;
    const float ca = std::cos(azimuth), sa = std::sin(azimuth);
    auto project = [&](float x, float y, float z) {
        return ImVec2{center.x + r * (y * ca - x * sa), center.y + r * (up * (x * ca + y * sa) - across * z)};
    };
    auto front = [&](float x, float y, float z) { return across * (x * ca + y * sa) + up * z >= 0; };
    dl->AddCircleFilled(center, r, gray(9), 96);
    dl->AddCircle(center, r, gray(96), 96, 1);
    constexpr int steps = 96;
    for (int ring = 0; ring < 3; ++ring) {
        for (int j = 0; j < steps; ++j) {
            auto point = [&](int k, float* p) {
                const float c = std::cos(k * tau / steps), s = std::sin(k * tau / steps);
                p[0] = ring == 0 ? 0 : c;
                p[1] = ring == 0 ? c : ring == 1 ? 0 : s;
                p[2] = ring == 2 ? 0 : s;
            };
            float a[3], b[3];
            point(j, a);
            point(j + 1, b);
            const bool in_front = front(a[0], a[1], a[2]);
            // The equator doubles as the phase legend.
            const ImU32 c = ring == 2 ? fade(phase((j + .5f) * tau / steps), in_front ? 255 : 105) : gray(in_front ? 70 : 34);
            dl->AddLine(project(a[0], a[1], a[2]), project(b[0], b[1], b[2]), c, ring == 2 && in_front ? 2.f : 1.f);
        }
    }
    dl->AddLine(project(-1, 0, 0), project(1, 0, 0), gray(52));
    dl->AddLine(project(0, -1, 0), project(0, 1, 0), gray(52));
    dl->AddLine(project(0, 0, -1), project(0, 0, 1), gray(52));
    if (labels) {
        auto label = [&](ImVec2 at, const std::string& str) {
            const ImVec2 s = ui::CalcTextSize(str.c_str());
            dl->AddText({at.x - s.x / 2, at.y - s.y / 2}, muted, str.c_str());
        };
        label({center.x, center.y - r - 11}, ket("|0>"));
        label({center.x, center.y + r + 11}, ket("|1>"));
        label(project(1.17f, 0, 0), "x");
        label(project(0, 1.17f, 0), "y");
    }

    const float x = ease(EaseBloch + key, static_cast<float>(view.bloch_x), static_cast<float>(view.bloch_x));
    const float y = ease(EaseBloch + key + 1, static_cast<float>(view.bloch_y), static_cast<float>(view.bloch_y));
    const float z = ease(EaseBloch + key + 2, static_cast<float>(view.bloch_z), static_cast<float>(view.bloch_z));
    const float flat = std::hypot(x, y), length = std::hypot(flat, z);
    // Phase is undefined on the poles, so the arrow settles on the color of phase 0 there.
    const ImU32 c = mix(phase(0), phase(std::atan2(y, x)), flat * 2.5f);
    if (labels && flat > .06f && std::abs(z) > .06f) {
        const ImVec2 foot = project(x, y, 0);
        dashed(dl, center, foot, fade(c, 130));
        dashed(dl, foot, project(x, y, z), fade(c, 130));
    }
    const ImVec2 end = project(x, y, z);
    const float scale = std::clamp(r / 95, .55f, 1.f);
    dl->AddCircleFilled(center, 2.5f * scale, gray(150));
    if (length < .02f) return;
    const float dx = end.x - center.x, dy = end.y - center.y, reach = std::hypot(dx, dy);
    if (reach < 14 * scale) {
        dl->AddLine(center, end, c, 3 * scale);
        dl->AddCircleFilled(end, 5 * scale, c);
        return;
    }
    const float ux = dx / reach, uy = dy / reach, head = 13 * scale, wing = 5.5f * scale;
    const ImVec2 neck{end.x - ux * head, end.y - uy * head};
    dl->AddLine(center, {neck.x + ux, neck.y + uy}, c, 3 * scale);
    dl->AddTriangleFilled(end, {neck.x - uy * wing, neck.y + ux * wing}, {neck.x + uy * wing, neck.y - ux * wing}, c);
}
}  // namespace kit
