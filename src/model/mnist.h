#pragma once

#include "digits.h"

#include <string>
#include <vector>

struct LabelledImage {
    Image image{};
    int digit = 0;
    bool finished = true;  // false while it is still being drawn
};

// Reads a pair of MNIST files; empty if one is missing or damaged
std::vector<LabelledImage> readMnist(const std::string& imagePath, const std::string& labelPath);
