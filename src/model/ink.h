#pragma once

#include "digits.h"

#include <vector>

struct Point {
    float x = 0.0f;
    float y = 0.0f;
};

// The path of the pen from touching the paper to lifting it
using Stroke = std::vector<Point>;
using Drawing = std::vector<Stroke>;

// Pen radius the game draws with, in pixels of the small image
constexpr float PEN_RADIUS = 1.2f;

float inkLength(const Drawing& drawing);

// The first part of a drawing in the order it was drawn, 0 = nothing, 1 = everything
Drawing firstPart(const Drawing& drawing, float part);

// Where a point of the drawing ends up in the small image: p * scale + (dx, dy)
struct Placement {
    float scale = 1.0f;
    float dx = 0.0f;
    float dy = 0.0f;
};

// Turns pen strokes into the small image the network reads, scaled and centred. `paper` is
// the side of the drawing area; much smaller drawings stay small, so a dot isn't blown up.
Image renderInk(const Drawing& drawing, float paper, float radius = PEN_RADIUS,
                Placement* placement = nullptr);
