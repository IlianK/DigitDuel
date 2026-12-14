#include "samples.h"

#include "handwriting.h"

#include <cmath>

namespace {
constexpr double ORIGINAL_SHARE = 0.35;     // the MNIST image itself, slightly warped
constexpr double HANDWRITING_SHARE = 0.2;   // our own variants; the rest are traced strokes
constexpr double PEN_AT_WORK_SHARE = 0.5;   // of everything that is drawn from strokes
constexpr double COMPLETE_SHARE = 0.3;      // of those: all ink is there, but the pen hasn't rested yet

float between(std::mt19937& rng, float low, float high) {
    return std::uniform_real_distribution<float>(low, high)(rng);
}

Image warp(const Image& image, std::mt19937& rng) {
    const float turn = between(rng, -0.18f, 0.18f), slant = between(rng, -0.15f, 0.15f);
    const float sx = between(rng, 0.9f, 1.15f), sy = between(rng, 0.9f, 1.15f);
    const float dx = between(rng, -1.0f, 1.0f), dy = between(rng, -1.0f, 1.0f);
    const float c = std::cos(turn), s = std::sin(turn);
    constexpr float MIDDLE = SIDE / 2.0f;
    auto pixel = [&](int x, int y) {
        return x < 0 || y < 0 || x >= SIDE || y >= SIDE ? 0.0f : image[y * SIDE + x];
    };
    Image result{};
    for (int y = 0; y < SIDE; ++y)
        for (int x = 0; x < SIDE; ++x) {
            const float u = x - MIDDLE - dx, v = y - MIDDLE - dy;
            const float fx = (c * u + s * v) * sx + slant * v + MIDDLE, fy = (c * v - s * u) * sy + MIDDLE;
            const int ix = static_cast<int>(std::floor(fx)), iy = static_cast<int>(std::floor(fy));
            const float tx = fx - ix, ty = fy - iy;
            result[y * SIDE + x] = (pixel(ix, iy) * (1 - tx) + pixel(ix + 1, iy) * tx) * (1 - ty) +
                                   (pixel(ix, iy + 1) * (1 - tx) + pixel(ix + 1, iy + 1) * tx) * ty;
        }
    return result;
}

float extent(const Drawing& drawing) {
    float left = 1e9f, top = 1e9f, right = -1e9f, bottom = -1e9f;
    for (const Stroke& stroke : drawing)
        for (Point p : stroke) {
            left = std::min(left, p.x);
            right = std::max(right, p.x);
            top = std::min(top, p.y);
            bottom = std::max(bottom, p.y);
        }
    return std::max({right - left, bottom - top, 1e-3f});
}
}  // namespace

LabelledImage makeSample(const TracedDigit& source, std::mt19937& rng) {
    const float kind = between(rng, 0.0f, 1.0f);
    if (kind < ORIGINAL_SHARE) return {warp(source.original, rng), source.digit, true};

    Drawing drawing;
    if (kind < ORIGINAL_SHARE + HANDWRITING_SHARE) {
        const int variant = std::uniform_int_distribution<int>(0, variantCount(source.digit) - 1)(rng);
        drawing = writeDigit(source.digit, variant, rng);
    } else {
        drawing = source.strokes;
    }
    drawing = distort(drawing, rng);
    // People fill between a third and nearly all of the paper
    const float paper = extent(drawing) / between(rng, 0.35f, 0.95f);
    const bool finished = between(rng, 0.0f, 1.0f) >= PEN_AT_WORK_SHARE;
    if (!finished && between(rng, 0.0f, 1.0f) >= COMPLETE_SHARE) drawing = firstPart(drawing, between(rng, 0.08f, 1.0f));
    return {renderInk(drawing, paper, between(rng, 0.8f, 1.7f)), source.digit, finished};
}
