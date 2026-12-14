#include "network.h"

#include <cmath>
#include <cstring>
#include <fstream>
#include <random>

namespace {
// A layer of filters: every output map adds up all input maps, each slid under its own kernel
struct Filters {
    int inMaps, inSide, outMaps, kernel;
    constexpr int outSide() const { return inSide - kernel + 1; }
    constexpr int outSize() const { return outMaps * outSide() * outSide(); }
    constexpr int kernelWeights() const { return outMaps * inMaps * kernel * kernel; }
    constexpr int weightCount() const { return kernelWeights() + outMaps; }
};

constexpr Filters CONV1{1, SIDE, 16, 5};
constexpr int POOL1 = CONV1.outSide() / 2;
constexpr int POOLED1 = CONV1.outMaps * POOL1 * POOL1;
constexpr Filters CONV2{CONV1.outMaps, POOL1, 32, 3};
constexpr int POOL2 = CONV2.outSide() / 2;
constexpr int POOLED2 = CONV2.outMaps * POOL2 * POOL2;
constexpr int HIDDEN_INPUTS = POOLED2 + 1;  // the last one tells whether the digit is finished
constexpr int HIDDEN = 96;

// Where each layer's weights start
constexpr int AT_CONV1 = 0;
constexpr int AT_CONV2 = AT_CONV1 + CONV1.weightCount();
constexpr int AT_HIDDEN = AT_CONV2 + CONV2.weightCount();
constexpr int AT_OUTPUT = AT_HIDDEN + HIDDEN_INPUTS * HIDDEN + HIDDEN;
constexpr int WEIGHTS = AT_OUTPUT + HIDDEN * DIGITS + DIGITS;

template <class T>
void filterForward(const Filters& f, const T* weights, const T* in, T* out) {
    const int side = f.outSide();
    const T* bias = weights + f.kernelWeights();
    for (int o = 0; o < f.outMaps; ++o) {
        T* map = out + o * side * side;
        std::fill(map, map + side * side, bias[o]);
        for (int i = 0; i < f.inMaps; ++i) {
            const T* source = in + i * f.inSide * f.inSide;
            for (int ky = 0; ky < f.kernel; ++ky)
                for (int kx = 0; kx < f.kernel; ++kx) {
                    const T w = *weights++;
                    for (int y = 0; y < side; ++y) {
                        const T* a = source + (y + ky) * f.inSide + kx;
                        T* b = map + y * side;
                        for (int x = 0; x < side; ++x) b[x] += w * a[x];
                    }
                }
        }
    }
    const int size = f.outSize();
    for (int k = 0; k < size; ++k) out[k] = std::max(out[k], T(0));
}

// `slopeOut` is the slope of the error for every output, `slopeIn` (optional) for every input
template <class T>
void filterBackward(const Filters& f, const T* weights, const T* in, const T* slopeOut,
                    T* slopes, T* slopeIn) {
    const int side = f.outSide();
    T* slopeBias = slopes + f.kernelWeights();
    for (int o = 0; o < f.outMaps; ++o) {
        const T* map = slopeOut + o * side * side;
        for (int k = 0; k < side * side; ++k) slopeBias[o] += map[k];
        for (int i = 0; i < f.inMaps; ++i) {
            const T* source = in + i * f.inSide * f.inSide;
            T* target = slopeIn ? slopeIn + i * f.inSide * f.inSide : nullptr;
            for (int ky = 0; ky < f.kernel; ++ky)
                for (int kx = 0; kx < f.kernel; ++kx) {
                    const T w = *weights++;
                    T sum = 0;
                    for (int y = 0; y < side; ++y) {
                        const int row = (y + ky) * f.inSide + kx;
                        const T* a = source + row;
                        const T* b = map + y * side;
                        for (int x = 0; x < side; ++x) sum += a[x] * b[x];
                        if (!target) continue;
                        T* t = target + row;
                        for (int x = 0; x < side; ++x) t[x] += w * b[x];
                    }
                    *slopes++ += sum;
                }
        }
    }
}

// Keeps the largest value of every 2x2 block
template <class T>
void pool(const T* in, int maps, int side, T* out, int* from) {
    const int half = side / 2;
    for (int m = 0; m < maps; ++m)
        for (int y = 0; y < half; ++y)
            for (int x = 0; x < half; ++x) {
                const int corner = m * side * side + 2 * y * side + 2 * x;
                int best = corner;
                for (int k : {corner + 1, corner + side, corner + side + 1})
                    if (in[k] > in[best]) best = k;
                *out++ = in[best];
                *from++ = best;
            }
}

// Sends each slope back to the value that won. Values cut to 0 by the ReLU don't learn.
template <class T>
void unpool(const T* slopeOut, const int* from, int count, const T* in, T* slopeIn, int inCount) {
    std::fill(slopeIn, slopeIn + inCount, T(0));
    for (int k = 0; k < count; ++k)
        if (in[from[k]] > 0) slopeIn[from[k]] += slopeOut[k];
}

template <class T>
void denseForward(const T* weights, const T* in, int inCount, T* out, int outCount) {
    const T* bias = weights + inCount * outCount;
    for (int o = 0; o < outCount; ++o) out[o] = bias[o];
    for (int i = 0; i < inCount; ++i) {
        const T value = in[i];
        const T* w = weights + i * outCount;
        if (value == T(0)) continue;
        for (int o = 0; o < outCount; ++o) out[o] += w[o] * value;
    }
}

template <class T>
void denseBackward(const T* weights, const T* in, int inCount, const T* slopeOut, int outCount,
                   T* slopes, T* slopeIn) {
    T* slopeBias = slopes + inCount * outCount;
    for (int o = 0; o < outCount; ++o) slopeBias[o] += slopeOut[o];
    for (int i = 0; i < inCount; ++i) {
        const T value = in[i];
        const T* w = weights + i * outCount;
        T* s = slopes + i * outCount;
        T sum = 0;
        for (int o = 0; o < outCount; ++o) {
            s[o] += value * slopeOut[o];
            sum += w[o] * slopeOut[o];
        }
        slopeIn[i] = sum;
    }
}

constexpr char MAGIC[8] = {'D', 'I', 'G', 'I', 'T', 'S', '0', '2'};
}  // namespace

template <class T>
BasicNetwork<T>::Memory::Memory()
    : maps1(CONV1.outSize()),
      pooled1(POOLED1),
      maps2(CONV2.outSize()),
      pooled2(HIDDEN_INPUTS),
      hidden(HIDDEN),
      from1(POOLED1),
      from2(POOLED2),
      slopePooled1(POOLED1),
      slopeMaps(std::max(CONV1.outSize(), CONV2.outSize())),
      slopePooled2(HIDDEN_INPUTS),
      slopeHidden(HIDDEN) {}

template <class T>
BasicNetwork<T>::BasicNetwork() : weights(WEIGHTS, T(0)) {}

// Random start, scaled so that signals keep their size from layer to layer
template <class T>
void BasicNetwork<T>::randomise(std::uint32_t seed) {
    std::mt19937 rng(seed);
    std::fill(weights.begin(), weights.end(), T(0));
    auto fill = [&](int at, int count, int inputs) {
        std::normal_distribution<double> normal(0.0, std::sqrt(2.0 / inputs));
        for (int k = 0; k < count; ++k) weights[at + k] = static_cast<T>(normal(rng));
    };
    fill(AT_CONV1, CONV1.kernelWeights(), CONV1.inMaps * CONV1.kernel * CONV1.kernel);
    fill(AT_CONV2, CONV2.kernelWeights(), CONV2.inMaps * CONV2.kernel * CONV2.kernel);
    fill(AT_HIDDEN, HIDDEN_INPUTS * HIDDEN, HIDDEN_INPUTS);
    fill(AT_OUTPUT, HIDDEN * DIGITS, HIDDEN);
}

template <class T>
std::array<T, DIGITS> BasicNetwork<T>::run(const Image& image, bool finished, Memory& m) const {
    const T* w = weights.data();
    std::array<T, PIXELS> input;
    std::copy(image.begin(), image.end(), input.begin());
    filterForward(CONV1, w + AT_CONV1, input.data(), m.maps1.data());
    pool(m.maps1.data(), CONV1.outMaps, CONV1.outSide(), m.pooled1.data(), m.from1.data());
    filterForward(CONV2, w + AT_CONV2, m.pooled1.data(), m.maps2.data());
    pool(m.maps2.data(), CONV2.outMaps, CONV2.outSide(), m.pooled2.data(), m.from2.data());
    m.pooled2[POOLED2] = finished ? T(1) : T(0);
    denseForward(w + AT_HIDDEN, m.pooled2.data(), HIDDEN_INPUTS, m.hidden.data(), HIDDEN);
    for (T& h : m.hidden) h = std::max(h, T(0));
    denseForward(w + AT_OUTPUT, m.hidden.data(), HIDDEN, m.output.data(), DIGITS);

    // Softmax: positive numbers that add up to 1
    const T highest = *std::max_element(m.output.begin(), m.output.end());
    T sum = 0;
    for (T& o : m.output) sum += (o = std::exp(o - highest));
    for (T& o : m.output) o /= sum;
    return m.output;
}

template <class T>
T BasicNetwork<T>::learn(const Image& image, bool finished, int digit, Memory& m, std::vector<T>& slopes) const {
    run(image, finished, m);
    const T* w = weights.data();
    T* s = slopes.data();

    std::array<T, DIGITS> slopeOutput = m.output;  // softmax and log cancel out nicely
    slopeOutput[digit] -= T(1);

    denseBackward(w + AT_OUTPUT, m.hidden.data(), HIDDEN, slopeOutput.data(), DIGITS,
                  s + AT_OUTPUT, m.slopeHidden.data());
    for (int h = 0; h < HIDDEN; ++h)
        if (m.hidden[h] <= 0) m.slopeHidden[h] = 0;
    denseBackward(w + AT_HIDDEN, m.pooled2.data(), HIDDEN_INPUTS, m.slopeHidden.data(), HIDDEN,
                  s + AT_HIDDEN, m.slopePooled2.data());

    unpool(m.slopePooled2.data(), m.from2.data(), POOLED2, m.maps2.data(), m.slopeMaps.data(),
           CONV2.outSize());
    std::fill(m.slopePooled1.begin(), m.slopePooled1.end(), T(0));
    filterBackward(CONV2, w + AT_CONV2, m.pooled1.data(), m.slopeMaps.data(), s + AT_CONV2,
                   m.slopePooled1.data());

    unpool(m.slopePooled1.data(), m.from1.data(), POOLED1, m.maps1.data(), m.slopeMaps.data(),
           CONV1.outSize());
    std::array<T, PIXELS> input;
    std::copy(image.begin(), image.end(), input.begin());
    filterBackward<T>(CONV1, w + AT_CONV1, input.data(), m.slopeMaps.data(), s + AT_CONV1, nullptr);

    return -std::log(std::max(m.output[digit], T(1e-12)));
}

template class BasicNetwork<float>;
template class BasicNetwork<double>;

bool saveNetwork(const Network& network, const std::string& path) {
    std::ofstream file(path, std::ios::binary);
    const std::int32_t count = static_cast<std::int32_t>(network.weights.size());
    file.write(MAGIC, sizeof MAGIC);
    file.write(reinterpret_cast<const char*>(&count), sizeof count);
    file.write(reinterpret_cast<const char*>(network.weights.data()), count * sizeof(float));
    return file.good();
}

bool loadNetwork(Network& network, const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    char magic[sizeof MAGIC] = {};
    std::int32_t count = 0;
    file.read(magic, sizeof magic);
    file.read(reinterpret_cast<char*>(&count), sizeof count);
    if (!file || std::memcmp(magic, MAGIC, sizeof MAGIC) != 0 || count != WEIGHTS) return false;
    std::vector<float> weights(WEIGHTS);
    file.read(reinterpret_cast<char*>(weights.data()), count * sizeof(float));
    if (!file || !std::all_of(weights.begin(), weights.end(), [](float w) { return std::isfinite(w); }))
        return false;
    network.weights = std::move(weights);
    return true;
}
