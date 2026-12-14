#include "artist.h"

#include "model/handwriting.h"

#include <cmath>
#include <istream>
#include <limits>
#include <numeric>
#include <ostream>

namespace {
constexpr int LONG = 7, SHORT = 3;  // points of the two strokes
constexpr int NUMBERS = 2 * (LONG + SHORT) + 1;
constexpr int BEST = 16;            // attempts that shape the next round
constexpr int LOOKS = 4;            // each attempt is judged several times, slightly distorted
constexpr float FIRST_SPREAD = 0.22f, SMALLEST_SPREAD = 0.012f, SETTLED_SPREAD = 0.02f;
constexpr float AFTER_LIKE = 0.06f, AFTER_CHANGE = 0.08f;
constexpr float KEEP_SPREAD = 0.8f;
constexpr float LIKED = 4.0f, REJECTED = -8.0f;
constexpr float UNREADABLE = -12.0f;
constexpr std::size_t MOST_OPINIONS = 12;
constexpr int SAVED_HISTORY = Artist::LONGEST * 4;

// Blurred, so that drawings count as alike even if their lines don't quite meet
Image look(const Drawing& drawing) {
    Image image = renderInk(drawing, Artist::PAPER);
    for (int pass = 0; pass < 3; ++pass) {
        const Image sharp = image;
        for (int y = 1; y < SIDE - 1; ++y)
            for (int x = 1; x < SIDE - 1; ++x) {
                float sum = 0.0f;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx) sum += sharp[(y + dy) * SIDE + x + dx];
                image[y * SIDE + x] = sum / 9.0f;
            }
    }
    return image;
}

// 1 = the same, 0 = clearly different
float alike(const Image& a, const Image& b) {
    float ab = 0.0f, aa = 1e-6f, bb = 1e-6f;
    for (int k = 0; k < PIXELS; ++k) {
        ab += a[k] * b[k];
        aa += a[k] * a[k];
        bb += b[k] * b[k];
    }
    const float close = std::max(0.0f, (ab / std::sqrt(aa * bb) - 0.6f) / 0.4f);
    return close * close;
}

template <class T>
void put(std::ostream& out, T value) {
    out.write(reinterpret_cast<const char*>(&value), sizeof value);
}
template <class T>
bool get(std::istream& in, T& value) {
    in.read(reinterpret_cast<char*>(&value), sizeof value);
    return static_cast<bool>(in);
}
}  // namespace

Drawing drawShape(const Artist::Shape& shape) {
    Stroke first, second;
    for (int i = 0; i < LONG; ++i) first.push_back({shape[2 * i], shape[2 * i + 1]});
    for (int i = LONG; i < LONG + SHORT; ++i) second.push_back({shape[2 * i], shape[2 * i + 1]});
    Drawing drawing = {smoothCurve(first)};
    if (shape[NUMBERS - 1] > 0.0f) drawing.push_back(smoothCurve(second));

    constexpr float INF = std::numeric_limits<float>::infinity();
    float left = INF, top = INF, right = -INF, bottom = -INF;
    for (const Stroke& stroke : drawing)
        for (Point p : stroke) {
            left = std::min(left, p.x);
            right = std::max(right, p.x);
            top = std::min(top, p.y);
            bottom = std::max(bottom, p.y);
        }
    const float scale = 1.0f / std::max({right - left, bottom - top, 1e-3f});
    for (Stroke& stroke : drawing)
        for (Point& p : stroke)
            p = {0.5f + (p.x - (left + right) / 2) * scale, 0.5f + (p.y - (top + bottom) / 2) * scale};
    return drawing;
}

Artist::Artist(int digit, std::uint32_t seed) : digit_(digit), rng_(seed) { scribble(); }

void Artist::scribble() {
    std::normal_distribution<float> normal(0.0f, 1.0f);
    middle_.assign(NUMBERS, 0.0f);
    spread_.assign(NUMBERS, FIRST_SPREAD);
    for (int i = 0; i < NUMBERS - 1; ++i) middle_[i] = 0.5f + FIRST_SPREAD * normal(rng_);
    spread_.back() = 0.5f;
    current_ = {middle_, drawShape(middle_), {}};
    shown_.clear();
    history_.clear();
    breakAt_ = LONGEST;
}

float Artist::taste(const Drawing& drawing) const {
    if (opinions_.empty()) return 0.0f;
    const Image own = look(drawing);
    float liked = 0.0f, rejected = 0.0f;
    for (const Opinion& o : opinions_) {
        float& most = o.good ? liked : rejected;
        most = std::max(most, alike(own, o.look));
    }
    return LIKED * liked + REJECTED * rejected;
}

Artist::Reward Artist::judge(const Drawing& drawing, Reader& reader, float inkCost, std::mt19937& rng, float* sure) const {
    Reward reward;
    float certain = 0.0f;
    for (int k = 0; k < LOOKS; ++k) {
        const Reading reading = reader.read(distort(drawing, rng), PAPER);
        if (reading.empty) {
            reward.read += UNREADABLE;
            continue;
        }
        float others = 0.0f;
        for (int d = 0; d < DIGITS; ++d)
            if (d != digit_) others += reading.scores[d];
        const float odds = std::log(std::max(reading.scores[digit_], 1e-9f)) - std::log(std::max(others, 1e-9f));
        reward.read += std::min(odds, MOST_FOR_READING);
        certain += reading.scores[digit_];
    }
    reward.read /= LOOKS;
    reward.ink = -inkCost * inkLength(drawing);
    reward.taste = taste(drawing);
    if (sure) *sure = certain / LOOKS;
    return reward;
}

// An evolution strategy: attempts scatter around the average shape, and the best of them
// decide where the average moves and how far the next round may stray
void Artist::practise(Reader& reader, float inkCost) {
    std::normal_distribution<float> normal(0.0f, 1.0f);
    std::vector<Attempt> attempts(ATTEMPTS);
    float sure = 0.0f;
    for (Attempt& a : attempts) {
        a.shape = middle_;
        for (int k = 0; k < NUMBERS; ++k) a.shape[k] += spread_[k] * normal(rng_);
        a.drawing = drawShape(a.shape);
        float one = 0.0f;
        a.reward = judge(a.drawing, reader, inkCost, rng_, &one);
        sure += one / ATTEMPTS;
    }
    std::sort(attempts.begin(), attempts.end(),
              [](const Attempt& a, const Attempt& b) { return a.reward.total() > b.reward.total(); });

    Shape average(NUMBERS, 0.0f), scatter(NUMBERS, 0.0f);
    float all = 0.0f;
    for (int i = 0; i < BEST; ++i) {
        const float weight = std::log(BEST + 0.5f) - std::log(i + 1.0f);  // the best count most
        all += weight;
        for (int k = 0; k < NUMBERS; ++k) {
            const float change = attempts[i].shape[k] - middle_[k];
            average[k] += weight * change;
            scatter[k] += weight * change * change;
        }
    }
    for (int k = 0; k < NUMBERS; ++k) {
        middle_[k] += average[k] / all;
        const float wide = KEEP_SPREAD * spread_[k] * spread_[k] + (1.0f - KEEP_SPREAD) * scatter[k] / all;
        spread_[k] = std::max(SMALLEST_SPREAD, std::sqrt(wide));
    }

    current_ = {middle_, drawShape(middle_), {}};
    current_.reward = judge(current_.drawing, reader, inkCost, rng_, nullptr);
    shown_.clear();
    for (int i = 0; i < SHOWN; ++i) shown_.push_back(attempts[i * ATTEMPTS / (2 * SHOWN)]);
    history_.push_back(sure);
}

void Artist::addOpinion(const Drawing& drawing, bool good) {
    if (opinions_.size() >= MOST_OPINIONS) opinions_.erase(opinions_.begin());
    opinions_.push_back({look(drawing), good});
}

void Artist::like(const Attempt& attempt) {
    addOpinion(attempt.drawing, true);
    middle_ = attempt.shape;
    current_ = attempt;
    std::fill(spread_.begin(), spread_.end(), AFTER_LIKE);
    breakAt_ = rounds() + LONGEST;
}

void Artist::likeCurrent() { addOpinion(current_.drawing, true); }

void Artist::reject() {
    addOpinion(current_.drawing, false);
    scribble();
}

void Artist::startOver() {
    opinions_.clear();
    scribble();
}

void Artist::wakeUp() {
    for (float& s : spread_) s = std::max(s, AFTER_CHANGE);
    breakAt_ = rounds() + LONGEST;
}

bool Artist::settled() const {
    if (rounds() < 20) return false;
    return rounds() >= breakAt_ || *std::max_element(spread_.begin(), spread_.end()) < SETTLED_SPREAD;
}

int Artist::likes() const {
    return static_cast<int>(std::count_if(opinions_.begin(), opinions_.end(), [](const Opinion& o) { return o.good; }));
}

int Artist::rejections() const { return static_cast<int>(opinions_.size()) - likes(); }

void Artist::save(std::ostream& out) const {
    for (float m : middle_) put(out, m);
    for (float s : spread_) put(out, s);
    put(out, static_cast<std::int32_t>(std::min(rounds(), SAVED_HISTORY)));
    for (std::size_t i = history_.size() - std::min(rounds(), SAVED_HISTORY); i < history_.size(); ++i) put(out, history_[i]);
    put(out, static_cast<std::int32_t>(opinions_.size()));
    for (const Opinion& o : opinions_) {
        put(out, static_cast<std::uint8_t>(o.good));
        for (float ink : o.look) put(out, ink);
    }
}

bool Artist::load(std::istream& in) {
    Shape middle(NUMBERS), spread(NUMBERS);
    std::int32_t rounds = 0, opinions = 0;
    bool fine = true;
    for (float& m : middle) fine = fine && get(in, m) && std::isfinite(m);
    for (float& s : spread) fine = fine && get(in, s) && std::isfinite(s) && s > 0.0f;
    fine = fine && get(in, rounds) && rounds >= 0 && rounds <= SAVED_HISTORY;
    if (!fine) return false;
    std::vector<float> history(rounds);
    for (float& h : history) fine = fine && get(in, h) && h >= 0.0f && h <= 1.001f;
    fine = fine && get(in, opinions) && opinions >= 0 && opinions <= static_cast<std::int32_t>(MOST_OPINIONS);
    if (!fine) return false;
    std::vector<Opinion> list(opinions);
    for (Opinion& o : list) {
        std::uint8_t good = 0;
        fine = fine && get(in, good);
        o.good = good != 0;
        for (float& ink : o.look) fine = fine && get(in, ink) && std::isfinite(ink);
    }
    if (!fine) return false;
    middle_ = middle;
    spread_ = spread;
    history_ = history;
    opinions_ = list;
    breakAt_ = rounds + LONGEST;
    current_ = {middle_, drawShape(middle_), {}};
    shown_.clear();
    return true;
}
