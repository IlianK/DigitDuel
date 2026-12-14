#pragma once

#include "network.h"
#include "samples.h"

#include <cstdint>
#include <vector>

// Teaches a network with the Adam method, spread over all processor cores. Gives the same
// result every time for the same seed, no matter how many cores there are.
class Trainer {
public:
    Trainer(Network& network, std::uint32_t seed);

    // One pass over all digits in random order, returns the average error
    double epoch(const std::vector<TracedDigit>& digits, float rateAtStart, float rateAtEnd);

private:
    Network& network_;
    std::uint32_t seed_;
    std::uint32_t epochs_ = 0;
    long steps_ = 0;
    std::vector<float> momentum_, spread_;

    void update(const std::vector<float>& slopes, float rate);
};
