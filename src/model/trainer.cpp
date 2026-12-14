#include "trainer.h"

#include "parallel.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <utility>

namespace {
constexpr int BATCH = 128;
constexpr int GROUP = 8;  // samples summed up by one thread before the groups are added
constexpr int GROUPS = BATCH / GROUP;
constexpr float KEEP_MOMENTUM = 0.9f;
constexpr float KEEP_SPREAD = 0.999f;
constexpr float DECAY = 1e-4f;  // pulls unused weights towards 0
}  // namespace

Trainer::Trainer(Network& network, std::uint32_t seed)
    : network_(network), seed_(seed), momentum_(network.weights.size()), spread_(network.weights.size()) {}

double Trainer::epoch(const std::vector<TracedDigit>& digits, float rateAtStart, float rateAtEnd) {
    ++epochs_;
    std::vector<int> order(digits.size());
    std::iota(order.begin(), order.end(), 0);
    std::mt19937 rng(seed_ + epochs_);
    std::shuffle(order.begin(), order.end(), rng);

    struct Group {
        Network::Memory memory;
        std::vector<float> slopes;
        double error = 0.0;
    };
    std::vector<Group> groups(GROUPS);
    for (Group& g : groups) g.slopes.resize(network_.weights.size());

    const int count = static_cast<int>(digits.size());
    double error = 0.0;
    for (int start = 0; start < count; start += BATCH) {
        const int size = std::min(BATCH, count - start);
        inParallel((size + GROUP - 1) / GROUP, [&](int g) {
            Group& group = groups[g];
            for (int i = g * GROUP; i < std::min((g + 1) * GROUP, size); ++i) {
                std::seed_seq seeds{seed_, epochs_, static_cast<std::uint32_t>(start + i)};
                std::mt19937 own(seeds);
                const LabelledImage sample = makeSample(digits[order[start + i]], own);
                group.error += network_.learn(sample.image, sample.finished, sample.digit, group.memory, group.slopes);
            }
        });
        std::vector<float>& sum = groups[0].slopes;
        for (int g = 1; g < GROUPS; ++g)
            for (std::size_t w = 0; w < sum.size(); ++w) sum[w] += groups[g].slopes[w];
        for (float& slope : sum) slope /= static_cast<float>(size);

        const float t = static_cast<float>(start) / count;
        update(sum, rateAtStart + (rateAtEnd - rateAtStart) * t);
        for (Group& g : groups) {
            std::fill(g.slopes.begin(), g.slopes.end(), 0.0f);
            error += std::exchange(g.error, 0.0);
        }
    }
    return error / std::max(count, 1);
}

// Adam: steps in the average direction of the last slopes, smaller where they vary a lot
void Trainer::update(const std::vector<float>& slopes, float rate) {
    ++steps_;
    const float fixMomentum = 1.0f / (1.0f - std::pow(KEEP_MOMENTUM, static_cast<float>(steps_)));
    const float fixSpread = 1.0f / (1.0f - std::pow(KEEP_SPREAD, static_cast<float>(steps_)));
    for (std::size_t w = 0; w < slopes.size(); ++w) {
        momentum_[w] = KEEP_MOMENTUM * momentum_[w] + (1.0f - KEEP_MOMENTUM) * slopes[w];
        spread_[w] = KEEP_SPREAD * spread_[w] + (1.0f - KEEP_SPREAD) * slopes[w] * slopes[w];
        const float step = momentum_[w] * fixMomentum / (std::sqrt(spread_[w] * fixSpread) + 1e-8f);
        network_.weights[w] -= rate * (step + DECAY * network_.weights[w]);
    }
}
