#pragma once

#include <algorithm>
#include <array>

constexpr int SIDE = 28;
constexpr int PIXELS = SIDE * SIDE;
constexpr int DIGITS = 10;

// Row by row from the top left, 0 = empty, 1 = full ink
using Image = std::array<float, PIXELS>;
// One probability per digit
using Scores = std::array<float, DIGITS>;

inline int bestDigit(const Scores& scores) {
    return static_cast<int>(std::max_element(scores.begin(), scores.end()) - scores.begin());
}
