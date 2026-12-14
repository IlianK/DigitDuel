#pragma once

#include "ink.h"

#include <random>

// Ways people write each digit, with the pen strokes in their usual order. MNIST comes
// from the USA, where hardly anyone writes a 1 with a long upstroke or crosses a 7.
int variantCount(int digit);
// One variant, slightly different every time. Fills roughly the square from 0 to 1.
Drawing writeDigit(int digit, int variant, std::mt19937& rng);

// A smooth curve through all points (Catmull-Rom); two equal points make a corner
Stroke smoothCurve(const Stroke& through);

// Slants, turns, stretches and bends a drawing a little, around its own centre
Drawing distort(const Drawing& drawing, std::mt19937& rng);
