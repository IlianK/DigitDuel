#include "reader.h"

#include <cmath>
#include <utility>

namespace {
// Drawings shorter than this part of the paper are ignored
constexpr float SHORTEST = 0.08f;
constexpr int PATCH = 3;
}  // namespace

Reading Reader::read(const Drawing& drawing, float paper, bool finished) {
    if (inkLength(drawing) < SHORTEST * paper) return {};
    Placement placement;
    Reading reading = readImage(renderInk(drawing, paper, PEN_RADIUS, &placement), finished);
    reading.placement = placement;
    return reading;
}

Reading Reader::readImage(const Image& image, bool finished) {
    Reading reading;
    reading.seen = image;
    reading.scores = network_.run(image, finished, memory_);
    reading.finished = finished;
    reading.empty = false;
    return reading;
}

float Reader::evidence(const Image& image, bool finished, int digit) {
    const Scores scores = network_.run(image, finished, memory_);
    float others = 0.0f;
    for (int d = 0; d < DIGITS; ++d)
        if (d != digit) others += scores[d];
    return std::log(std::max(scores[digit], 1e-9f)) - std::log(std::max(others, 1e-9f));
}

Image Reader::influence(const Reading& reading, int digit) {
    const Image& image = reading.seen;
    const float before = evidence(image, reading.finished, digit);
    Image sum{}, times{};
    for (int y = 0; y + PATCH <= SIDE; ++y)
        for (int x = y % 2; x + PATCH <= SIDE; x += 2) {
            Image without = image;
            float ink = 0.0f;
            for (int py = y; py < y + PATCH; ++py)
                for (int px = x; px < x + PATCH; ++px) ink += std::exchange(without[py * SIDE + px], 0.0f);
            if (ink < 0.5f) continue;
            const float change = before - evidence(without, reading.finished, digit);
            for (int py = y; py < y + PATCH; ++py)
                for (int px = x; px < x + PATCH; ++px) {
                    sum[py * SIDE + px] += change;
                    times[py * SIDE + px] += 1.0f;
                }
        }

    float strongest = 1.0f;  // weak influences stay pale instead of being blown up
    for (int k = 0; k < PIXELS; ++k) {
        sum[k] = image[k] > 0.0f && times[k] > 0.0f ? sum[k] / times[k] : 0.0f;
        strongest = std::max(strongest, std::abs(sum[k]));
    }
    for (float& value : sum) value /= strongest;
    return sum;
}
