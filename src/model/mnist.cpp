#include "mnist.h"

#include <cstdint>
#include <fstream>

namespace {
std::uint32_t readNumber(std::ifstream& file) {
    unsigned char b[4] = {};
    file.read(reinterpret_cast<char*>(b), 4);
    return std::uint32_t(b[0]) << 24 | std::uint32_t(b[1]) << 16 | std::uint32_t(b[2]) << 8 | b[3];
}
}  // namespace

std::vector<LabelledImage> readMnist(const std::string& imagePath, const std::string& labelPath) {
    std::ifstream images(imagePath, std::ios::binary), labels(labelPath, std::ios::binary);
    if (readNumber(images) != 0x803 || readNumber(labels) != 0x801) return {};
    const std::uint32_t count = readNumber(images);
    if (readNumber(labels) != count || readNumber(images) != SIDE || readNumber(images) != SIDE) return {};

    std::vector<LabelledImage> result;
    std::array<unsigned char, PIXELS> bytes;
    for (std::uint32_t i = 0; i < count; ++i) {
        LabelledImage item;
        images.read(reinterpret_cast<char*>(bytes.data()), PIXELS);
        item.digit = labels.get();
        if (!images || !labels || item.digit >= DIGITS) return {};
        for (int k = 0; k < PIXELS; ++k) item.image[k] = bytes[k] / 255.0f;
        result.push_back(item);
    }
    return result;
}
