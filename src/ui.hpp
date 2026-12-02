#pragma once

#include "raylib.h"
#include <string>

namespace lightlab {
inline bool isLengthControl(int action) {
    return action == 3 || action == 12 || action == 36 || action == 37 || action == 39;
}

inline bool isAngleControl(int action) {
    return action == 1 || action == 2 || action == 13 || action == 14 || action == 15;
}

inline constexpr Color paper = {18, 26, 39, 255};
inline constexpr Color ink = {239, 245, 253, 255};
inline constexpr Color muted = {177, 193, 214, 255};
inline constexpr Color border = {57, 76, 101, 255};
inline constexpr Color panelCard = {25, 38, 57, 255};
inline constexpr Color teal = {25, 144, 162, 255};
inline constexpr Color mirrorColor = {131, 218, 244, 255};
inline constexpr Color wallColor = {239, 137, 118, 255};
inline constexpr Color prismColor = {142, 174, 255, 255};
inline constexpr Color splitterColor = {218, 156, 255, 255};
inline constexpr Color detectorColor = {88, 232, 199, 255};
inline constexpr Color lightColors[] = {{255, 215, 50, 255}, {255, 48, 69, 255},   {63, 255, 121, 255},
                                        {37, 233, 255, 255}, {200, 102, 255, 255}, {246, 250, 255, 255},
                                        {60, 125, 255, 255}};
inline constexpr const char* colorNames[] = {"Yellow / 589 nm",     "Red / 650 nm",          "Green / 532 nm",
                                             "Cyan / blue + green", "Purple / violet + red", "White / 15 bands",
                                             "Blue / 460 nm"};

struct Pointer {
    Vector2 position{};
    bool pressed = false;
    bool down = false;
    bool released = false;
};

class Ui {
public:
    Pointer pointer;
    bool pointerHand = false;
    std::string tooltip;
    float pixelScale = 1, scrollDelta = 0;
    Vector2 pixelOffset{};
    Rectangle tooltipBounds{0, 0, 1280, 776};
    void load();
    void unload();
    void begin();
    void finish(bool updateCursor = true);
    void text(const std::string& label, float x, float y, float size, Color color = ink, bool heavy = false);
    void center(const std::string& label, float x, float y, float size, Color color = ink, bool heavy = false);
    std::string elide(std::string label, float width, float size, bool heavy = false) const;
    void tag(const std::string& label, float centerX, float y, float size, Color color);
    float wrapped(const std::string& text, float x, float y, float width, float size, Color color = ink);
    void beginClip(Rectangle rect);
    void scrollText(const std::string& text, Rectangle rect, float size, float& scroll);
    bool button(Rectangle rect, const std::string& label, bool selected = false, bool enabled = true);
    bool toggle(Rectangle rect, const std::string& label, bool value);
    bool slider(const std::string& id, Rectangle rect, float& value, float minimum, float maximum, bool enabled = true);
    bool hovered(Rectangle rect) const;
    void hint(Rectangle rect, const std::string& label);

private:
    Font regular{}, bold{};
    std::string activeSlider;
};
} // namespace lightlab
