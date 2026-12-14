// Trains the model of DigitDuel: train_digits [data folder] [assets folder] [epochs]
#include "model/handwriting.h"
#include "model/mistakes.h"
#include "model/mnist.h"
#include "model/parallel.h"
#include "model/reader.h"
#include "model/tracing.h"
#include "model/trainer.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
constexpr std::uint32_t SEED = 2024;
constexpr float HIGHEST_RATE = 0.002f;
constexpr float PAPER = 32.0f;  // in pixels of a traced image

std::vector<TracedDigit> trace(const std::vector<LabelledImage>& images) {
    std::vector<TracedDigit> result(images.size());
    inParallel(static_cast<int>(images.size()), [&](int i) {
        result[i] = {images[i].image, traceStrokes(images[i].image), images[i].digit};
    });
    return result;
}

double percentRight(const Network& network, const std::vector<LabelledImage>& samples) {
    std::vector<char> right(samples.size());
    inParallel(static_cast<int>(samples.size()), [&](int i) {
        thread_local Network::Memory memory;
        right[i] = bestDigit(network.run(samples[i].image, samples[i].finished, memory)) == samples[i].digit;
    });
    return 100.0 * std::count(right.begin(), right.end(), 1) / std::max<std::size_t>(samples.size(), 1);
}

// Draws every test digit bit by bit and stops at the first guess the model is sure of
void reportEarlyGuesses(const Network& network, const std::vector<TracedDigit>& digits) {
    std::printf("\nGuessing while the digit is being drawn:\n"
                "  sure at   right   never sure   needs on average\n");
    for (float sure : {0.7f, 0.8f, 0.9f, 0.95f, 0.98f}) {
        std::vector<int> result(digits.size());  // percent drawn, negative = wrong, 0 = never
        inParallel(static_cast<int>(digits.size()), [&](int i) {
            thread_local Network::Memory memory;
            for (int part = 10; part <= 100; part += 5) {
                const Scores scores =
                    network.run(renderInk(firstPart(digits[i].strokes, part / 100.0f), PAPER), false, memory);
                const int guess = bestDigit(scores);
                if (scores[guess] < sure) continue;
                result[i] = guess == digits[i].digit ? part : -part;
                break;
            }
        });
        int right = 0, never = 0, drawn = 0;
        for (int r : result) {
            right += r > 0;
            never += r == 0;
            drawn += std::abs(r);
        }
        const double count = static_cast<double>(digits.size());
        std::printf("  %5.0f%%   %5.1f%%   %9.1f%%   %7.0f%% of the ink\n", sure * 100.0, 100.0 * right / (count - never),
                    100.0 * never / count, drawn / (count - never));
    }
}
}  // namespace

int main(int argc, char** argv) {
    const std::string data = argc > 1 ? argv[1] : "data", assets = argc > 2 ? argv[2] : "assets";
    const int epochs = argc > 3 ? std::atoi(argv[3]) : 60;

    const auto trainImages = readMnist(data + "/train-images-idx3-ubyte", data + "/train-labels-idx1-ubyte");
    const auto testImages = readMnist(data + "/t10k-images-idx3-ubyte", data + "/t10k-labels-idx1-ubyte");
    if (trainImages.empty() || testImages.empty()) {
        std::fprintf(stderr, "No digits in %s. Run tools/get-data.sh first.\n", data.c_str());
        return 1;
    }
    std::printf("Tracing the strokes of %zu digits...\n", trainImages.size() + testImages.size());
    const auto train = trace(trainImages), test = trace(testImages);

    // Test digits drawn the way the game draws them, and the same ones half finished
    std::vector<LabelledImage> drawn, half;
    for (const TracedDigit& t : test) {
        drawn.push_back({renderInk(t.strokes, PAPER), t.digit, true});
        half.push_back({renderInk(firstPart(t.strokes, 0.5f), PAPER), t.digit, false});
    }

    Network network;
    network.randomise(SEED);
    Trainer trainer(network, SEED);
    std::printf("Training %zu weights\n epoch   error   test right   redrawn   half drawn   seconds\n",
                network.weights.size());
    const auto started = std::chrono::steady_clock::now();
    for (int e = 0; e < epochs; ++e) {
        // Learns ever more carefully, along half a cosine
        auto rate = [&](int at) {
            const float t = static_cast<float>(at) / epochs;
            return HIGHEST_RATE * (0.5f + 0.5f * std::cos(3.14159f * t)) + 1e-6f;
        };
        const double error = trainer.epoch(train, rate(e), rate(e + 1));
        const std::chrono::duration<double> seconds = std::chrono::steady_clock::now() - started;
        std::printf("%6d  %6.3f  %9.2f%%  %7.2f%%  %9.2f%%  %8.0f\n", e + 1, error, percentRight(network, testImages),
                    percentRight(network, drawn), percentRight(network, half), seconds.count());
        std::fflush(stdout);
    }
    reportEarlyGuesses(network, test);

    Mistakes mistakes;
    Network::Memory memory;
    for (const LabelledImage& t : testImages) mistakes.add(t.image, t.digit, network.run(t.image, true, memory));
    if (!saveNetwork(network, assets + "/model.bin") || !mistakes.save(assets + "/mistakes.bin")) {
        std::fprintf(stderr, "Can't write to %s\n", assets.c_str());
        return 1;
    }
    std::printf("\n%d of %d test digits wrong. Saved to %s\n", mistakes.wrong(), mistakes.total(), assets.c_str());
    return 0;
}
