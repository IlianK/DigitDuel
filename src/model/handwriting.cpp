#include "handwriting.h"

#include <array>
#include <cmath>
#include <limits>

namespace {
// Points a curve passes through. Two equal points in a row make a sharp corner.
const std::array<std::vector<Drawing>, DIGITS> VARIANTS = {{
    // 0: from the top to the left, or to the right
    {{{{.55f, 0}, {.2f, .15f}, {.08f, .5f}, {.22f, .88f}, {.5f, 1}, {.8f, .85f}, {.92f, .5f}, {.78f, .13f}, {.55f, 0}}},
     {{{.45f, .02f}, {.78f, .13f}, {.9f, .5f}, {.75f, .87f}, {.48f, 1}, {.2f, .85f}, {.1f, .5f}, {.25f, .12f}, {.5f, 0}}}},
    // 1: a line, with an upstroke, with a short hook, with a foot
    {{{{.5f, 0}, {.5f, .5f}, {.48f, 1}}},
     {{{.2f, .42f}, {.4f, .22f}, {.62f, 0}, {.62f, 0}, {.62f, .5f}, {.62f, 1}}},
     {{{.12f, .55f}, {.4f, .28f}, {.68f, 0}, {.68f, 0}, {.68f, .5f}, {.67f, 1}}},
     {{{.38f, .2f}, {.55f, 0}, {.55f, 0}, {.55f, .5f}, {.55f, 1}}},
     {{{.3f, .25f}, {.52f, 0}, {.52f, 0}, {.52f, .5f}, {.52f, 1}}, {{.25f, 1}, {.5f, 1}, {.8f, 1}}}},
    // 2: with a corner, with a loop at the foot
    {{{{.12f, .25f}, {.3f, .04f}, {.6f, 0}, {.82f, .2f}, {.75f, .45f}, {.45f, .75f}, {.1f, 1}, {.1f, 1}, {.5f, .99f}, {.9f, .98f}}},
     {{{.12f, .22f}, {.35f, .02f}, {.7f, .08f}, {.78f, .35f}, {.5f, .7f}, {.2f, .95f}, {.1f, .85f}, {.3f, .8f}, {.6f, .97f}, {.92f, .92f}}}},
    // 3: round, with a flat top
    {{{{.15f, .12f}, {.45f, 0}, {.78f, .12f}, {.75f, .35f}, {.42f, .48f}, {.42f, .48f}, {.78f, .56f}, {.85f, .8f}, {.5f, 1}, {.12f, .88f}}},
     {{{.15f, 0}, {.5f, 0}, {.82f, 0}, {.82f, 0}, {.6f, .22f}, {.42f, .42f}, {.42f, .42f}, {.78f, .52f}, {.84f, .78f}, {.5f, 1}, {.12f, .88f}}}},
    // 4: open, with a slanted line, in one go
    {{{{.2f, 0}, {.17f, .3f}, {.12f, .55f}, {.12f, .55f}, {.5f, .56f}, {.9f, .55f}}, {{.68f, .12f}, {.67f, .5f}, {.66f, 1}}},
     {{{.55f, 0}, {.32f, .33f}, {.06f, .66f}, {.06f, .66f}, {.5f, .66f}, {.95f, .66f}}, {{.65f, .38f}, {.65f, .7f}, {.64f, 1}}},
     {{{.68f, 1}, {.68f, .5f}, {.68f, 0}, {.68f, 0}, {.4f, .3f}, {.08f, .66f}, {.08f, .66f}, {.5f, .67f}, {.95f, .67f}}}},
    // 5: top line last, in one go
    {{{{.25f, .02f}, {.22f, .2f}, {.2f, .42f}, {.2f, .42f}, {.52f, .36f}, {.82f, .52f}, {.8f, .82f}, {.5f, 1}, {.14f, .92f}}, {{.25f, .02f}, {.5f, .01f}, {.82f, 0}}},
     {{{.82f, 0}, {.5f, .01f}, {.25f, .02f}, {.25f, .02f}, {.22f, .2f}, {.2f, .42f}, {.2f, .42f}, {.52f, .36f}, {.82f, .52f}, {.8f, .82f}, {.5f, 1}, {.14f, .92f}}}},
    // 6: curved, straight
    {{{{.7f, 0}, {.35f, .2f}, {.15f, .6f}, {.22f, .92f}, {.52f, 1}, {.8f, .85f}, {.78f, .6f}, {.5f, .5f}, {.22f, .65f}}},
     {{{.55f, 0}, {.3f, .35f}, {.17f, .7f}, {.35f, .97f}, {.65f, .97f}, {.82f, .75f}, {.65f, .55f}, {.35f, .58f}, {.18f, .75f}}}},
    // 7: plain, curved, crossed, crossed with a hook
    {{{{.1f, .02f}, {.5f, .01f}, {.88f, 0}, {.88f, 0}, {.65f, .4f}, {.38f, 1}}},
     {{{.1f, .1f}, {.45f, .02f}, {.85f, .05f}, {.75f, .35f}, {.5f, .65f}, {.42f, 1}}},
     {{{.1f, .02f}, {.5f, .01f}, {.88f, 0}, {.88f, 0}, {.65f, .45f}, {.4f, 1}}, {{.32f, .5f}, {.6f, .49f}, {.86f, .48f}}},
     {{{.1f, .16f}, {.12f, .02f}, {.12f, .02f}, {.5f, .02f}, {.88f, 0}, {.88f, 0}, {.65f, .45f}, {.42f, 1}}, {{.35f, .52f}, {.6f, .5f}, {.84f, .48f}}}},
    // 8: like an S, two circles
    {{{{.75f, .12f}, {.5f, 0}, {.24f, .14f}, {.32f, .38f}, {.68f, .58f}, {.82f, .8f}, {.5f, 1}, {.18f, .82f}, {.3f, .58f}, {.68f, .38f}, {.75f, .12f}}},
     {{{.5f, 0}, {.27f, .12f}, {.28f, .36f}, {.5f, .47f}, {.73f, .36f}, {.74f, .12f}, {.5f, 0}}, {{.5f, .47f}, {.2f, .6f}, {.2f, .88f}, {.5f, 1}, {.8f, .88f}, {.8f, .6f}, {.5f, .47f}}}},
    // 9: with a straight line, with a hook
    {{{{.78f, .18f}, {.5f, 0}, {.2f, .15f}, {.2f, .42f}, {.5f, .52f}, {.78f, .35f}, {.79f, .15f}, {.79f, .15f}, {.76f, .6f}, {.7f, 1}}},
     {{{.78f, .18f}, {.5f, 0}, {.2f, .15f}, {.2f, .42f}, {.5f, .52f}, {.78f, .35f}, {.8f, .15f}, {.82f, .6f}, {.7f, .92f}, {.4f, 1}, {.15f, .9f}}}},
}};

float between(std::mt19937& rng, float low, float high) {
    return std::uniform_real_distribution<float>(low, high)(rng);
}

bool same(Point a, Point b) { return a.x == b.x && a.y == b.y; }
}  // namespace

Stroke smoothCurve(const Stroke& through) {
    constexpr int STEPS = 8;
    Stroke result;
    const int count = static_cast<int>(through.size());
    for (int i = 0; i + 1 < count; ++i) {
        const Point b = through[i], c = through[i + 1];
        if (same(b, c)) continue;
        Point a = through[std::max(i - 1, 0)], d = through[std::min(i + 2, count - 1)];
        for (int k = 0; k < STEPS; ++k) {
            const float t = static_cast<float>(k) / STEPS;
            auto at = [t](float p0, float p1, float p2, float p3) {
                return 0.5f * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t +
                               (3 * p1 - p0 - 3 * p2 + p3) * t * t * t);
            };
            result.push_back({at(a.x, b.x, c.x, d.x), at(a.y, b.y, c.y, d.y)});
        }
    }
    result.push_back(through.back());
    return result;
}
int variantCount(int digit) { return static_cast<int>(VARIANTS[digit].size()); }

Drawing writeDigit(int digit, int variant, std::mt19937& rng) {
    std::normal_distribution<float> wobble(0.0f, 0.03f);
    Drawing drawing;
    for (Stroke stroke : VARIANTS[digit][variant]) {
        for (std::size_t i = 0; i < stroke.size(); ++i) {
            if (i > 0 && same(VARIANTS[digit][variant][drawing.size()][i - 1], stroke[i]))
                stroke[i] = stroke[i - 1];  // keep corners sharp
            else
                stroke[i] = {stroke[i].x + wobble(rng), stroke[i].y + wobble(rng)};
        }
        drawing.push_back(smoothCurve(stroke));
    }
    return drawing;
}

Drawing distort(const Drawing& drawing, std::mt19937& rng) {
    constexpr float INF = std::numeric_limits<float>::infinity();
    float left = INF, top = INF, right = -INF, bottom = -INF;
    for (const Stroke& stroke : drawing)
        for (Point p : stroke) {
            left = std::min(left, p.x);
            right = std::max(right, p.x);
            top = std::min(top, p.y);
            bottom = std::max(bottom, p.y);
        }
    const float cx = (left + right) / 2, cy = (top + bottom) / 2;
    const float size = std::max({right - left, bottom - top, 1e-6f});

    const float turn = between(rng, -0.2f, 0.2f), slant = between(rng, -0.2f, 0.2f);
    const float width = between(rng, 0.75f, 1.25f), height = between(rng, 0.85f, 1.15f);
    const float bendX = between(rng, -0.04f, 0.04f), bendY = between(rng, -0.04f, 0.04f);
    const float waveX = between(rng, 0.0f, 6.28f), waveY = between(rng, 0.0f, 6.28f);
    const float c = std::cos(turn), s = std::sin(turn);

    Drawing result = drawing;
    for (Stroke& stroke : result)
        for (Point& p : stroke) {
            float x = (p.x - cx) / size, y = (p.y - cy) / size;
            x += bendX * std::sin(5.0f * y + waveX);
            y += bendY * std::sin(5.0f * x + waveY);
            x = x * width + slant * y;
            y *= height;
            p = {cx + (c * x - s * y) * size, cy + (s * x + c * y) * size};
        }
    return result;
}
