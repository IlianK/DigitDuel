#include "mistakes.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>

namespace {
constexpr char MAGIC[8] = {'M', 'I', 'S', 'S', 'E', 'D', '0', '1'};
constexpr std::int32_t MOST_EXAMPLES = 100000;

template <class T>
void put(std::ofstream& file, T value) {
    file.write(reinterpret_cast<const char*>(&value), sizeof value);
}

template <class T>
T get(std::ifstream& file) {
    T value{};
    file.read(reinterpret_cast<char*>(&value), sizeof value);
    return value;
}
}  // namespace

int Mistakes::total() const {
    int sum = 0;
    for (const auto& row : counts)
        for (int count : row) sum += count;
    return sum;
}

int Mistakes::wrong() const {
    int sum = total();
    for (int d = 0; d < DIGITS; ++d) sum -= counts[d][d];
    return sum;
}

void Mistakes::add(const Image& image, int digit, const Scores& scores) {
    const int guess = bestDigit(scores);
    ++counts[digit][guess];
    if (guess != digit) examples.push_back({digit, guess, scores[guess], image});
}

bool Mistakes::save(const std::string& path) const {
    std::ofstream file(path, std::ios::binary);
    file.write(MAGIC, sizeof MAGIC);
    for (const auto& row : counts)
        for (int count : row) put<std::int32_t>(file, count);
    put<std::int32_t>(file, static_cast<std::int32_t>(examples.size()));
    for (const Example& e : examples) {
        put<std::uint8_t>(file, static_cast<std::uint8_t>(e.digit));
        put<std::uint8_t>(file, static_cast<std::uint8_t>(e.guess));
        put<float>(file, e.confidence);
        for (float ink : e.image) put<std::uint8_t>(file, static_cast<std::uint8_t>(std::lround(ink * 255.0f)));
    }
    return file.good();
}

bool Mistakes::load(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    char magic[sizeof MAGIC] = {};
    file.read(magic, sizeof magic);
    if (!file || std::memcmp(magic, MAGIC, sizeof MAGIC) != 0) return false;
    Mistakes loaded;
    for (auto& row : loaded.counts)
        for (int& count : row) count = get<std::int32_t>(file);
    const std::int32_t count = get<std::int32_t>(file);
    if (!file || count < 0 || count > MOST_EXAMPLES) return false;
    for (std::int32_t i = 0; i < count; ++i) {
        Example e;
        e.digit = get<std::uint8_t>(file);
        e.guess = get<std::uint8_t>(file);
        e.confidence = get<float>(file);
        for (float& ink : e.image) ink = get<std::uint8_t>(file) / 255.0f;
        if (!file || e.digit >= DIGITS || e.guess >= DIGITS) return false;
        loaded.examples.push_back(e);
    }
    *this = std::move(loaded);
    return true;
}
