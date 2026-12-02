#include "ui.hpp"
#include <sstream>
#include <algorithm>
#include <cstdlib>

namespace lightlab {
void Ui::load() {
#ifdef _WIN32
    const char* windows = std::getenv("WINDIR");
    std::string directory = std::string(windows ? windows : "C:/Windows") + "/Fonts/";
    regular = LoadFontEx((directory + "segoeui.ttf").c_str(), 48, nullptr, 0);
    bold = LoadFontEx((directory + "segoeuib.ttf").c_str(), 56, nullptr, 0);
#else
    for (const char* directory : {"/usr/share/fonts/truetype/dejavu/", "/usr/share/fonts/TTF/"}) {
        auto normalPath = std::string(directory) + "DejaVuSans.ttf";
        auto boldPath = std::string(directory) + "DejaVuSans-Bold.ttf";
        if (FileExists(normalPath.c_str()) && FileExists(boldPath.c_str())) {
            regular = LoadFontEx(normalPath.c_str(), 48, nullptr, 0);
            bold = LoadFontEx(boldPath.c_str(), 56, nullptr, 0);
            break;
        }
    }
#endif
    if (!regular.texture.id) {
        regular = GetFontDefault();
    }
    if (!bold.texture.id) {
        bold = GetFontDefault();
    }
    SetTextureFilter(regular.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(bold.texture, TEXTURE_FILTER_BILINEAR);
}

void Ui::unload() {
    if (regular.texture.id != GetFontDefault().texture.id) {
        UnloadFont(regular);
    }
    if (bold.texture.id != GetFontDefault().texture.id) {
        UnloadFont(bold);
    }
}

void Ui::begin() {
    tooltip.clear();
    pointerHand = false;
    if (!pointer.down) {
        activeSlider.clear();
    }
}

void Ui::text(const std::string& label, float x, float y, float size, Color color, bool heavy) {
    DrawTextEx(heavy ? bold : regular, label.c_str(), {x, y}, size, 0, color);
}

void Ui::center(const std::string& label, float x, float y, float size, Color color, bool heavy) {
    float width = MeasureTextEx(heavy ? bold : regular, label.c_str(), size, 0).x;
    text(label, x - width / 2, y, size, color, heavy);
}

float Ui::wrapped(const std::string& value, float x, float y, float width, float size, Color color) {
    float top = y;
    std::istringstream paragraphs(value);
    std::string paragraph;
    while (std::getline(paragraphs, paragraph)) {
        std::istringstream words(paragraph);
        std::string word, line;
        while (words >> word) {
            std::string next = line.empty() ? word : line + " " + word;
            if (!line.empty() && MeasureTextEx(regular, next.c_str(), size, 0).x > width) {
                text(line, x, y, size, color);
                y += size + 4;
                line = word;
            } else
                line = next;
        }
        text(line, x, y, size, color);
        y += size + 4;
    }
    return y - top;
}

std::string Ui::elide(std::string label, float width, float size, bool heavy) const {
    Font font = heavy ? bold : regular;
    if (MeasureTextEx(font, label.c_str(), size, 0).x <= width)
        return label;
    while (!label.empty()) {
        size_t end = label.size() - 1;
        while (end && (static_cast<unsigned char>(label[end]) & 0xc0) == 0x80)
            --end;
        label.resize(end);
        if (MeasureTextEx(font, (label + "...").c_str(), size, 0).x <= width)
            break;
    }
    return label + "...";
}

void Ui::tag(const std::string& label, float centerX, float y, float size, Color color) {
    float width = MeasureTextEx(bold, label.c_str(), size, 0).x + 18;
    Rectangle rect{centerX - width / 2, y, width, size + 10};
    DrawRectangleRounded(rect, .2f, 6, Fade(paper, .97f));
    DrawRectangleRoundedLinesEx(rect, .2f, 6, 1, Fade(color, .35f));
    center(label, centerX, y + 4, size, color, true);
}

bool Ui::hovered(Rectangle rect) const {
    return CheckCollisionPointRec(pointer.position, rect);
}

void Ui::beginClip(Rectangle rect) {
    BeginScissorMode(static_cast<int>(rect.x * pixelScale + pixelOffset.x),
                     static_cast<int>(rect.y * pixelScale + pixelOffset.y), static_cast<int>(rect.width * pixelScale),
                     static_cast<int>(rect.height * pixelScale));
}

void Ui::scrollText(const std::string& value, Rectangle rect, float size, float& scroll) {
    float height = wrapped(value, rect.x, -10000, rect.width - 20, size);
    if (hovered(rect))
        scroll -= scrollDelta * (size + 4) * 3;
    float maximum = std::max(0.f, height - rect.height);
    scroll = std::clamp(scroll, 0.f, maximum);
    beginClip(rect);
    wrapped(value, rect.x, rect.y - scroll, rect.width - 20, size);
    EndScissorMode();
    if (maximum > 0) {
        DrawRectangleRounded({rect.x + rect.width - 5, rect.y, 4, rect.height}, 1, 4, border);
        float thumb = std::max(24.f, rect.height * rect.height / height);
        DrawRectangleRounded({rect.x + rect.width - 5, rect.y + (rect.height - thumb) * scroll / maximum, 4, thumb}, 1,
                             4, muted);
    }
}

bool Ui::button(Rectangle rect, const std::string& label, bool selected, bool enabled) {
    bool hot = hovered(rect) && enabled;
    Color fill = selected ? teal : hot ? Color{43, 61, 83, 255} : Color{28, 40, 58, 255};
    DrawRectangleRounded(rect, .18f, 8, enabled ? fill : Color{22, 31, 45, 255});
    DrawRectangleRoundedLinesEx(rect, .12f, 8, 1, selected ? teal : border);
    center(label, rect.x + rect.width / 2, rect.y + (rect.height - 20) / 2, 20,
           !enabled   ? muted
           : selected ? WHITE
                      : ink,
           true);
    if (hot) {
        pointerHand = true;
    }
    return hot && pointer.pressed;
}

bool Ui::toggle(Rectangle rect, const std::string& label, bool value) {
    Rectangle mark = {rect.x, rect.y + 3, 18, 18};
    DrawRectangleRounded(mark, .12f, 4, value ? teal : Color{28, 40, 58, 255});
    DrawRectangleRoundedLinesEx(mark, .12f, 4, 1, value ? teal : border);
    if (value) {
        DrawLineEx({mark.x + 4, mark.y + 9}, {mark.x + 8, mark.y + 13}, 2, WHITE);
        DrawLineEx({mark.x + 8, mark.y + 13}, {mark.x + 15, mark.y + 5}, 2, WHITE);
    }
    text(label, rect.x + 29, rect.y, 19);
    if (hovered(rect)) {
        pointerHand = true;
    }
    return hovered(rect) && pointer.pressed;
}

bool Ui::slider(const std::string& id, Rectangle rect, float& value, float minimum, float maximum, bool enabled) {
    if (enabled && hovered(rect) && pointer.pressed) {
        activeSlider = id;
    }
    float old = value;
    if (enabled && activeSlider == id && pointer.down) {
        value = minimum + std::clamp((pointer.position.x - rect.x) / rect.width, 0.f, 1.f) * (maximum - minimum);
    }
    float fraction = std::clamp((value - minimum) / (maximum - minimum), 0.f, 1.f);
    float y = rect.y + rect.height / 2;
    DrawRectangleRounded({rect.x, y - 2, rect.width, 4}, 1, 8, border);
    DrawRectangleRounded({rect.x, y - 2, rect.width * fraction, 4}, 1, 8, enabled ? teal : muted);
    DrawCircleV({rect.x + rect.width * fraction, y}, 6, enabled ? teal : muted);
    DrawCircleV({rect.x + rect.width * fraction, y}, 2, WHITE);
    if (enabled && hovered(rect)) {
        pointerHand = true;
    }
    return old != value;
}

void Ui::hint(Rectangle rect, const std::string& label) {
    if (hovered(rect)) {
        tooltip = label;
    }
}

void Ui::finish(bool updateCursor) {
    if (!tooltip.empty()) {
        float width = std::min(MeasureTextEx(regular, tooltip.c_str(), 18, 0).x + 24, tooltipBounds.width - 16);
        float height = wrapped(tooltip, -10000, -10000, width - 24, 18) + 12;
        float x = std::clamp(pointer.position.x - width / 2, tooltipBounds.x + 8,
                             tooltipBounds.x + tooltipBounds.width - width - 8);
        float y = std::clamp(pointer.position.y + 25, tooltipBounds.y + 8,
                             tooltipBounds.y + tooltipBounds.height - height - 8);
        DrawRectangleRounded({x, y, width, height}, .1f, 8, Color{35, 49, 68, 255});
        wrapped(tooltip, x + 12, y + 6, width - 24, 18, WHITE);
    }
    if (updateCursor)
        SetMouseCursor(pointerHand ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT);
}
} // namespace lightlab
