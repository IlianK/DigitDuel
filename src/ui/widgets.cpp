#include "widgets.h"

#include <cmath>
#include <cstdio>

namespace {
constexpr float PEN = 11.0f;
constexpr float CLOSEST = 1.5f;  // between two points of a stroke
}  // namespace

void Button::draw(Painter& painter, Point mouse, bool strong, bool enabled) const {
    const bool hover = enabled && hit(mouse.x, mouse.y);
    Color face = strong ? mix(PANEL, ACCENT, 0.75f) : PANEL;
    if (hover) face = mix(face, TEXT, 0.12f);
    painter.frame(rect, face, strong ? face : LINE, 9.0f);
    const float size = std::min(17.0f, rect.h * 0.42f);
    const float y = rect.y + (rect.h - size * 1.2f) / 2;
    const Color ink = !enabled ? DIM : strong ? BACKGROUND : TEXT;
    painter.text(label, rect.x + rect.w / 2 - (shortcut.empty() ? 0 : 10), y, size, ink, Align::Center, strong);
    if (!shortcut.empty())
        painter.text(shortcut, rect.x + rect.w - 12, y + size * 0.2f, size * 0.75f, strong ? BACKGROUND : DIM, Align::Right);
}

bool Paper::press(float x, float y) {
    if (!rect.contains(x, y)) return false;
    penDown_ = true;
    rest_ = 0.0f;
    drawing_.push_back({{x - rect.x, y - rect.y}});
    ++version_;
    return true;
}

void Paper::move(float x, float y) {
    if (!penDown_) return;
    const Point p{std::clamp(x - rect.x, 0.0f, rect.w), std::clamp(y - rect.y, 0.0f, rect.h)};
    const Point last = drawing_.back().back();
    if (std::hypot(p.x - last.x, p.y - last.y) < CLOSEST) return;
    drawing_.back().push_back(p);
    ++version_;
}

void Paper::update(float seconds) {
    if (penDown_ || drawing_.empty()) return;
    const bool before = finished();
    rest_ += seconds;
    if (finished() != before) ++version_;
}

void Paper::undo() {
    if (drawing_.empty()) return;
    drawing_.pop_back();
    penDown_ = false;
    ++version_;
}

void Paper::clear() {
    drawing_.clear();
    penDown_ = false;
    ++version_;
}

void Paper::draw(Painter& painter, Color border) const {
    painter.frame(rect, PAPER, border, 14.0f, 2.0f);
}

void Paper::drawInk(Painter& painter, const std::function<Color(Point)>& color) const {
    painter.ink(drawing_, rect.x, rect.y, 1.0f, PEN, color);
}

void drawScores(Painter& painter, const Scores& scores, Rect box, int marked) {
    const float row = box.h / DIGITS;
    const int best = bestDigit(scores);
    for (int d = 0; d < DIGITS; ++d) {
        const float y = box.y + d * row;
        const bool leads = d == best && scores[d] > 0.0f;
        const Color color = leads ? TEXT : GRAY;
        if (d == marked) painter.fill({box.x - 8, y, box.w + 16, row}, mix(BACKGROUND, TEXT, 0.09f), 6.0f);
        const float size = std::min(18.0f, row * 0.66f), ty = y + (row - size * 1.2f) / 2;
        painter.text(std::to_string(d), box.x, ty, size, color, Align::Left, true);
        const Rect track{box.x + 26, y + row * 0.3f, box.w - 84, row * 0.4f};
        painter.fill(track, PANEL, row * 0.2f);
        const float w = track.w * scores[d];
        if (w >= 1.0f) painter.fill({track.x, track.y, std::max(w, track.h), track.h}, leads ? ACCENT : DIM, row * 0.2f);
        painter.text(percent(scores[d]), box.x + box.w, ty, size * 0.85f, color, Align::Right);
    }
}

Button backButton() { return {{24, 20, 92, 34}, "Menu", "Esc"}; }

void drawHeader(Painter& painter, Point mouse, const std::string& title, const std::string& hint) {
    backButton().draw(painter, mouse);
    painter.text(title, 134, 19, 25, TEXT, Align::Left, true);
    painter.text(hint, VIEW_W - 24, 28, 15, GRAY, Align::Right);
}

std::string aDigit(int digit) { return (digit == 8 ? "an " : "a ") + std::to_string(digit); }

int digitKey(SDL_Keycode key) {
    if (key >= SDLK_0 && key <= SDLK_9) return key - SDLK_0;
    if (key == SDLK_KP_0) return 0;
    if (key >= SDLK_KP_1 && key <= SDLK_KP_9) return key - SDLK_KP_1 + 1;
    return -1;
}

std::string seconds(float value) {
    char text[32];
    std::snprintf(text, sizeof text, "%.1f s", value);
    return text;
}

std::string percent(float value) {
    const int rounded = static_cast<int>(std::lround(value * 100.0f));
    return std::to_string(rounded == 100 && value < 0.9995f ? 99 : rounded) + "%";
}
