#pragma once

#include "digits.h"

#include <string>
#include <vector>

// How the model did on test digits it never saw in training
struct Mistakes {
    struct Example {
        int digit = 0;
        int guess = 0;
        float confidence = 0.0f;
        Image image{};
    };
    // [digit][guess]
    std::array<std::array<int, DIGITS>, DIGITS> counts{};
    std::vector<Example> examples;  // every wrong guess

    int total() const;
    int wrong() const;
    void add(const Image& image, int digit, const Scores& scores);

    bool save(const std::string& path) const;
    bool load(const std::string& path);
};
