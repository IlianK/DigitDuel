#pragma once

#include "digits.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

// Two layers of filters, one of neurons that also know if the pen is resting, ten digits.
// The game uses float; the tests use double to check the slopes precisely.
template <class T>
class BasicNetwork {
public:
    // Everything one pass computes, kept so that learn() can walk back through it
    struct Memory {
        std::vector<T> maps1, pooled1, maps2, pooled2, hidden;
        std::vector<int> from1, from2;  // which value won in each pooled 2x2 block
        std::array<T, DIGITS> output{};
        std::vector<T> slopePooled1, slopeMaps, slopePooled2, slopeHidden;
        Memory();
    };

    BasicNetwork();

    void randomise(std::uint32_t seed);

    // Probability of each digit
    std::array<T, DIGITS> run(const Image& image, bool finished, Memory& memory) const;

    // Runs the image, adds the slope of the error for every weight to `slopes` and
    // returns the error: -log(probability of the right digit)
    T learn(const Image& image, bool finished, int digit, Memory& memory, std::vector<T>& slopes) const;

    std::vector<T> weights;
};

using Network = BasicNetwork<float>;

// The model file: a short header followed by the weights as 32-bit floats
bool saveNetwork(const Network& network, const std::string& path);
bool loadNetwork(Network& network, const std::string& path);
