#pragma once

#include "ink.h"
#include "mnist.h"

#include <random>

// A training image together with the pen strokes traced from it
struct TracedDigit {
    Image original{};
    Drawing strokes;
    int digit = 0;
};

// One training sample: the digit drawn a little differently each time, and often not
// finished yet. Unfinished digits teach the network when it can't be sure.
LabelledImage makeSample(const TracedDigit& source, std::mt19937& rng);
