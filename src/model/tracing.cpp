#include "tracing.h"

#include <array>
#include <cmath>
#include <vector>

namespace {
constexpr int ZOOM = 3;
constexpr int BIG = SIDE * ZOOM + 2;  // with an empty border
constexpr float INK = 0.4f;
constexpr int SHORTEST = 5;  // shorter leftovers are just rough edges
constexpr int SMOOTHING = 3;

using Grid = std::vector<unsigned char>;
// Clockwise, starting at the top
constexpr std::array<int, 8> AROUND = {-BIG, -BIG + 1, 1, BIG + 1, BIG, BIG - 1, -1, -BIG - 1};

Grid enlarge(const Image& image) {
    Grid grid(BIG * BIG, 0);
    auto pixel = [&](int x, int y) {
        return x < 0 || y < 0 || x >= SIDE || y >= SIDE ? 0.0f : image[y * SIDE + x];
    };
    for (int y = 0; y < SIDE * ZOOM; ++y)
        for (int x = 0; x < SIDE * ZOOM; ++x) {
            const float fx = (x + 0.5f) / ZOOM - 0.5f, fy = (y + 0.5f) / ZOOM - 0.5f;
            const int ix = static_cast<int>(std::floor(fx)), iy = static_cast<int>(std::floor(fy));
            const float tx = fx - ix, ty = fy - iy;
            const float value = (pixel(ix, iy) * (1 - tx) + pixel(ix + 1, iy) * tx) * (1 - ty) +
                                (pixel(ix, iy + 1) * (1 - tx) + pixel(ix + 1, iy + 1) * tx) * ty;
            grid[(y + 1) * BIG + x + 1] = value > INK;
        }
    return grid;
}

// Zhang-Suen thinning: peels off the edge until a line of single pixels is left
void thin(Grid& grid) {
    std::vector<int> remove;
    for (bool changed = true; changed;) {
        changed = false;
        for (int pass = 0; pass < 2; ++pass) {
            remove.clear();
            for (int y = 1; y < BIG - 1; ++y)
                for (int x = 1; x < BIG - 1; ++x) {
                    const int at = y * BIG + x;
                    if (!grid[at]) continue;
                    std::array<int, 8> n;
                    int neighbours = 0, rises = 0;
                    for (int k = 0; k < 8; ++k) neighbours += n[k] = grid[at + AROUND[k]];
                    for (int k = 0; k < 8; ++k) rises += !n[k] && n[(k + 1) % 8];
                    if (neighbours < 2 || neighbours > 6 || rises != 1) continue;
                    const bool edge = pass == 0 ? !(n[0] && n[2] && n[4]) && !(n[2] && n[4] && n[6])
                                                : !(n[0] && n[2] && n[6]) && !(n[0] && n[4] && n[6]);
                    if (edge) remove.push_back(at);
                }
            for (int at : remove) grid[at] = 0;
            changed = changed || !remove.empty();
        }
    }
}

Point toPoint(int at) {
    return {(at % BIG - 1 + 0.5f) / ZOOM, (at / BIG - 1 + 0.5f) / ZOOM};
}

int neighbourCount(const Grid& grid, int at) {
    int count = 0;
    for (int step : AROUND) count += grid[at + step];
    return count;
}

// Where a person would start: at the topmost open end, or at the top of a closed shape
int findStart(const Grid& grid) {
    int top = -1, bottom = -1, end = -1;
    for (int at = 0; at < BIG * BIG; ++at) {
        if (!grid[at]) continue;
        if (top < 0) top = at;
        bottom = at;
        if (end < 0 && neighbourCount(grid, at) <= 1) end = at;
    }
    if (top < 0) return -1;
    return end >= 0 && end / BIG < (top / BIG + bottom / BIG) / 2 ? end : top;
}

Stroke follow(Grid& grid, int at, bool first) {
    std::vector<int> path = {at};
    grid[at] = 0;
    while (true) {
        // Direction of the last few pixels; a new stroke on top of a loop turns left
        const std::size_t back = std::min<std::size_t>(path.size() - 1, 5);
        const int before = path[path.size() - 1 - back];
        float dx = static_cast<float>(at % BIG - before % BIG), dy = static_cast<float>(at / BIG - before / BIG);
        if (back == 0 && first) dx = -1.0f, dy = 0.3f;
        int next = -1;
        float straightest = -1e9f;
        for (int k = 0; k < 8; ++k) {
            const int to = at + AROUND[k];
            if (!grid[to]) continue;
            const float sx = static_cast<float>(to % BIG - at % BIG), sy = static_cast<float>(to / BIG - at / BIG);
            const float straight = (sx * dx + sy * dy) / std::hypot(sx, sy);
            if (straight > straightest) {
                straightest = straight;
                next = to;
            }
        }
        if (next < 0) break;
        at = next;
        grid[at] = 0;
        path.push_back(at);
    }

    // Average neighbouring points, so the line doesn't follow the pixel steps
    Stroke stroke;
    const int count = static_cast<int>(path.size());
    for (int i = 0; i < count; ++i) {
        const int reach = std::min({SMOOTHING, i, count - 1 - i});
        Point sum;
        for (int k = i - reach; k <= i + reach; ++k) {
            const Point p = toPoint(path[k]);
            sum.x += p.x;
            sum.y += p.y;
        }
        stroke.push_back({sum.x / (2 * reach + 1), sum.y / (2 * reach + 1)});
    }
    return stroke;
}
}  // namespace

Drawing traceStrokes(const Image& image) {
    Grid grid = enlarge(image);
    thin(grid);
    Drawing drawing;
    for (int start = findStart(grid); start >= 0; start = findStart(grid)) {
        Stroke stroke = follow(grid, start, drawing.empty());
        if (drawing.empty() || stroke.size() >= SHORTEST) drawing.push_back(std::move(stroke));
    }
    return drawing;
}
