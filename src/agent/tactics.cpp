#include "tactics.h"

#include <cmath>
#include <fstream>

namespace {
constexpr float CURIOSITY = 0.35f;
// The overall result counts as much as this many rounds with the digit itself
constexpr float SHARED = 4.0f;

float middleHeight(const Stroke& stroke) {
    float sum = 0.0f;
    for (Point p : stroke) sum += p.y;
    return sum / std::max<std::size_t>(stroke.size(), 1);
}
}  // namespace

std::string tacticName(Tactic tactic) {
    switch (tactic) {
        case Tactic::Top: return "From the top";
        case Tactic::Bottom: return "From the bottom";
        case Tactic::Middle: return "From the middle";
    }
    return {};
}

Drawing reorder(const Drawing& drawing, Tactic tactic) {
    Drawing result;
    for (const Stroke& stroke : drawing) {
        if (stroke.size() < 2) continue;
        Stroke s = stroke;
        const bool fromBottom = tactic == Tactic::Bottom;
        if ((s.front().y > s.back().y) != fromBottom) std::reverse(s.begin(), s.end());
        if (tactic != Tactic::Middle) {
            result.push_back(s);
            continue;
        }
        // Two halves, both starting in the middle; the lower one first
        const std::size_t middle = s.size() / 2;
        result.emplace_back(s.begin() + middle, s.end());
        result.emplace_back(s.rend() - middle - 1, s.rend());
    }
    if (tactic != Tactic::Middle)
        std::stable_sort(result.begin(), result.end(), [tactic](const Stroke& a, const Stroke& b) {
            return tactic == Tactic::Top ? middleHeight(a) < middleHeight(b) : middleHeight(a) > middleHeight(b);
        });
    return result;
}

TacticLearner::Count TacticLearner::sum(Tactic tactic) const {
    Count all;
    for (const auto& digit : counts_) {
        all.rounds += digit[static_cast<int>(tactic)].rounds;
        all.won += digit[static_cast<int>(tactic)].won;
    }
    return all;
}

int TacticLearner::rounds(Tactic tactic) const { return sum(tactic).rounds; }

// Starts at one half and follows the results more closely the more there are
float TacticLearner::value(Tactic tactic) const {
    const Count all = sum(tactic);
    return (all.won + 1.0f) / (all.rounds + 2.0f);
}

float TacticLearner::value(int digit, Tactic tactic) const {
    const Count own = counts_[digit][static_cast<int>(tactic)];
    return (own.won + SHARED * value(tactic)) / (own.rounds + SHARED);
}

Tactic TacticLearner::choose(int digit, std::mt19937& rng) const {
    int all = 0;
    for (int t = 0; t < TACTICS; ++t) all += rounds(static_cast<Tactic>(t));
    std::uniform_real_distribution<float> tie(0.0f, 1e-3f);
    Tactic best = Tactic::Top;
    float highest = -1.0f;
    for (int t = 0; t < TACTICS; ++t) {
        const Tactic tactic = static_cast<Tactic>(t);
        const float unknown = CURIOSITY * std::sqrt(std::log(all + 1.0f) / (rounds(tactic) + 1.0f));
        const float hope = value(digit, tactic) + unknown + tie(rng);
        if (hope > highest) {
            highest = hope;
            best = tactic;
        }
    }
    return best;
}

void TacticLearner::learn(int digit, Tactic tactic, bool won) {
    Count& count = counts_[digit][static_cast<int>(tactic)];
    ++count.rounds;
    count.won += won;
}

bool TacticLearner::save(const std::string& path) const {
    std::ofstream file(path);
    for (const auto& digit : counts_)
        for (const Count& c : digit) file << c.rounds << ' ' << c.won << '\n';
    return file.good();
}

bool TacticLearner::load(const std::string& path) {
    std::ifstream file(path);
    auto counts = counts_;
    for (auto& digit : counts)
        for (Count& c : digit)
            if (!(file >> c.rounds >> c.won) || c.won < 0 || c.won > c.rounds || c.rounds > 1000000) return false;
    counts_ = counts;
    return true;
}
