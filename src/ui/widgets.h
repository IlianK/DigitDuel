#pragma once

#include "painter.h"

#include <string>
#include <vector>

// A button that remembers nothing but its place
struct Button {
    Rect rect;
    std::string label;
    std::string shortcut;  // shown on the right, e.g. "C"

    bool hit(float x, float y) const { return rect.contains(x, y); }
    void draw(Painter& painter, Point mouse, bool strong = false, bool enabled = true) const;
};

// The paper people draw on
class Paper {
public:
    explicit Paper(Rect rect) : rect(rect) {}

    bool press(float x, float y);  // true if a stroke begins
    void move(float x, float y);
    void release() { penDown_ = false; }
    void update(float seconds);
    void undo();
    void clear();

    const Drawing& drawing() const { return drawing_; }
    bool penDown() const { return penDown_; }
    // The pen has been resting for a moment, so the digit is probably complete
    bool finished() const { return !penDown_ && rest_ >= REST; }
    bool isEmpty() const { return drawing_.empty(); }
    float side() const { return rect.w; }
    // Goes up with every change of the ink or of finished()
    int version() const { return version_; }

    void draw(Painter& painter, Color border = LINE) const;                              // empty paper
    void drawInk(Painter& painter, const std::function<Color(Point)>& color) const;

    const Rect rect;

private:
    static constexpr float REST = 0.35f;  // longer than most people need between two strokes

    Drawing drawing_;
    float rest_ = 0.0f;
    bool penDown_ = false;
    int version_ = 0;
};

// Ten bars with the probability of each digit
void drawScores(Painter& painter, const Scores& scores, Rect box, int marked = -1);

// Title, hint and a way back to the menu at the top of every screen
Button backButton();
void drawHeader(Painter& painter, Point mouse, const std::string& title, const std::string& hint);

std::string aDigit(int digit);     // "a 7", "an 8"
int digitKey(SDL_Keycode key);     // 0 to 9, or -1 for any other key
std::string seconds(float value);  // "3.4 s"
std::string percent(float value);  // "97%", never "100%" unless it is certain
