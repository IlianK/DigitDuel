#include "ink.h"

#include <cmath>
#include <limits>

namespace {
// The digits fill a 20x20 box inside the 28x28 image, as in the training data
constexpr float BOX = 20.0f;
constexpr float SMALLEST_PART_OF_PAPER = 0.3f;
constexpr float SPACING = 0.35f;

float distance(Point a, Point b) { return std::hypot(a.x - b.x, a.y - b.y); }
}  // namespace

float inkLength(const Drawing& drawing) {
    float sum = 0.0f;
    for (const Stroke& stroke : drawing)
        for (std::size_t i = 1; i < stroke.size(); ++i) sum += distance(stroke[i - 1], stroke[i]);
    return sum;
}

Drawing firstPart(const Drawing& drawing, float part) {
    float left = inkLength(drawing) * part;
    Drawing result;
    for (const Stroke& stroke : drawing) {
        if (stroke.empty()) continue;
        result.push_back({stroke.front()});
        for (std::size_t i = 1; i < stroke.size(); ++i) {
            const Point a = stroke[i - 1], b = stroke[i];
            const float length = distance(a, b);
            if (length >= left) {
                const float t = length > 0.0f ? left / length : 0.0f;
                result.back().push_back({a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t});
                return result;
            }
            result.back().push_back(b);
            left -= length;
        }
    }
    return result;
}

Image renderInk(const Drawing& drawing, float paper, float radius, Placement* placement) {
    Image image{};
    constexpr float INF = std::numeric_limits<float>::infinity();
    float left = INF, top = INF, right = -INF, bottom = -INF;
    for (const Stroke& stroke : drawing)
        for (Point p : stroke) {
            left = std::min(left, p.x);
            right = std::max(right, p.x);
            top = std::min(top, p.y);
            bottom = std::max(bottom, p.y);
        }
    if (left > right) return image;

    const float size = std::max({right - left, bottom - top, SMALLEST_PART_OF_PAPER * paper, 1e-6f});
    const float scale = (BOX - 2.0f * radius) / size;

    // Evenly spaced dots along the strokes, in pixels
    std::vector<Point> dots;
    for (const Stroke& stroke : drawing)
        for (std::size_t i = 0; i < stroke.size(); ++i) {
            const Point b{(stroke[i].x - left) * scale, (stroke[i].y - top) * scale};
            if (i > 0) {
                const Point a{(stroke[i - 1].x - left) * scale, (stroke[i - 1].y - top) * scale};
                const int steps = static_cast<int>(distance(a, b) / SPACING);
                for (int k = 1; k <= steps; ++k) {
                    const float t = static_cast<float>(k) / (steps + 1);
                    dots.push_back({a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t});
                }
            }
            dots.push_back(b);
        }

    // Centre of the ink in the middle of the image, unless something would stick out.
    // Crowded dots count less, so the speed of the pen doesn't matter.
    float cx = 0.0f, cy = 0.0f, total = 0.0f;
    for (std::size_t i = 0; i < dots.size(); ++i) {
        const float before = i > 0 ? std::min(distance(dots[i - 1], dots[i]), SPACING * 2) : 0.0f;
        const float weight = before + 1e-4f;
        cx += dots[i].x * weight;
        cy += dots[i].y * weight;
        total += weight;
    }
    constexpr float MIDDLE = SIDE / 2.0f + 0.5f;
    auto shift = [&](float centre, float extent) {
        return std::clamp(MIDDLE - centre, radius + 0.5f, std::max(radius + 0.5f, SIDE - radius - 0.5f - extent));
    };
    const float dx = shift(cx / total, (right - left) * scale);
    const float dy = shift(cy / total, (bottom - top) * scale);

    if (placement) *placement = {scale, dx - left * scale, dy - top * scale};

    const float reach = radius + 0.5f;
    for (Point dot : dots) {
        const float x = dot.x + dx, y = dot.y + dy;
        const int y0 = std::max(0, static_cast<int>(y - reach)), y1 = std::min(SIDE - 1, static_cast<int>(y + reach));
        const int x0 = std::max(0, static_cast<int>(x - reach)), x1 = std::min(SIDE - 1, static_cast<int>(x + reach));
        for (int py = y0; py <= y1; ++py)
            for (int px = x0; px <= x1; ++px) {
                const float ink = reach - std::hypot(px + 0.5f - x, py + 0.5f - y);
                float& pixel = image[py * SIDE + px];
                pixel = std::max(pixel, std::min(ink, 1.0f));
            }
    }
    return image;
}
