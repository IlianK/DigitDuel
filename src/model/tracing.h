#pragma once

#include "ink.h"

// Guesses the pen strokes behind an image of a digit: thins the ink to a line and follows
// it from the top, always taking the straightest way on. Points are in image pixels.
Drawing traceStrokes(const Image& image);
