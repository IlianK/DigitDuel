#pragma once

#include "model/ink.h"

// Plays back a drawing at the speed of a calm hand
class Pen {
public:
    static constexpr float SPEED = 0.65f;  // drawing heights per second
    static constexpr float LIFT = 0.22f;   // seconds between two strokes

    // `scale`: height of the drawing in its own unit
    explicit Pen(Drawing drawing = {}, float scale = 1.0f);

    // What is on the paper after some seconds, and whether the pen touches it
    Drawing after(float seconds) const;
    bool isDown(float seconds) const;
    float duration() const { return duration_; }

private:
    Drawing drawing_;
    float speed_;
    float duration_ = 0.0f;
};
