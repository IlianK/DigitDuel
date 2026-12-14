#pragma once

#include "ink.h"
#include "network.h"

// What the model makes of a drawing
struct Reading {
    Image seen{};      // the small image it looked at
    Scores scores{};   // probability of each digit
    Placement placement;  // from the drawing to the small image
    bool finished = true;  // the pen was resting
    bool empty = true; // too little ink to say anything

    int digit() const { return empty ? -1 : bestDigit(scores); }
    float confidence() const { return empty ? 0.0f : scores[bestDigit(scores)]; }
};

class Reader {
public:
    bool load(const std::string& path) { return loadNetwork(network_, path); }

    // `finished` tells the model that nothing more will come
    Reading read(const Drawing& drawing, float paper, bool finished = true);
    Reading readImage(const Image& image, bool finished = true);

    // How much each inked pixel of a reading speaks for (> 0) or against (< 0) a digit, scaled to -1..1:
    // rubs out one small patch after another and watches how the score changes
    Image influence(const Reading& reading, int digit);

private:
    Network network_;
    Network::Memory memory_;

    // Log of the odds of a digit, which doesn't flatten out near 0% and 100%
    float evidence(const Image& image, bool finished, int digit);
};
