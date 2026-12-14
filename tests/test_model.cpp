// Tests of the network, the drawing code and the trained model. The MNIST files aren't needed.
#include "check.h"
#include "model/handwriting.h"
#include "model/mistakes.h"
#include "model/reader.h"
#include "model/tracing.h"
#include "model/trainer.h"

#include <cmath>
#include <cstdio>
#include <fstream>

namespace {
Image handwritten(int digit, int variant, std::mt19937& rng) {
    return renderInk(distort(writeDigit(digit, variant, rng), rng), 1.4f);
}

// The slope of every weight must match what really happens when the weight changes a little
void slopesAreCorrect() {
    BasicNetwork<double> network;
    network.randomise(7);
    BasicNetwork<double>::Memory memory;
    std::mt19937 rng(7);
    for (double& w : network.weights) w += std::normal_distribution<double>(0.0, 0.01)(rng);
    const Image image = handwritten(3, 0, rng);
    std::vector<double> slopes(network.weights.size(), 0.0);
    network.learn(image, true, 3, memory, slopes);

    int wrong = 0, nonZero = 0;
    for (std::size_t w = 0; w < slopes.size(); w += 13) {
        constexpr double STEP = 1e-6;
        const double before = network.weights[w];
        auto error = [&](double value) {
            network.weights[w] = value;
            return -std::log(network.run(image, true, memory)[3]);
        };
        const double measured = (error(before + STEP) - error(before - STEP)) / (2 * STEP);
        network.weights[w] = before;
        wrong += std::abs(measured - slopes[w]) > 1e-5 * std::max(1.0, std::abs(measured));
        nonZero += std::abs(measured) > 1e-6;
    }
    check(wrong == 0, "slopes match measured changes, wrong: " + std::to_string(wrong));
    check(nonZero > 500, "enough weights take part");
}

void probabilitiesAddUp() {
    Network network;
    network.randomise(1);
    Network::Memory memory;
    float sum = 0.0f;
    for (float p : network.run(Image{}, false, memory)) sum += p;
    check(std::abs(sum - 1.0f) < 1e-5f, "probabilities add up to 1");
}

// A few hand-made digits are enough to see the trainer learn
void trainingLearnsAndRepeats() {
    std::mt19937 rng(3);
    std::vector<TracedDigit> digits;
    for (int d = 0; d < DIGITS; ++d)
        for (int k = 0; k < 40; ++k) {
            const Image image = handwritten(d, k % variantCount(d), rng);
            digits.push_back({image, traceStrokes(image), d});
        }
    auto teach = [&](double& first, double& last) {
        Network network;
        network.randomise(5);
        Trainer trainer(network, 5);
        first = trainer.epoch(digits, 0.002f, 0.002f);
        for (int e = 0; e < 14; ++e) last = trainer.epoch(digits, 0.002f, 0.002f);
        return network.weights;
    };
    double first = 0, last = 0;
    const auto once = teach(first, last), twice = teach(first, last);
    check(last < 0.6 * first, "the error falls: " + std::to_string(first) + " -> " + std::to_string(last));
    check(once == twice, "training gives the same result every time");
}

void filesSurvive() {
    const std::string path = "test_digitduel.tmp";
    Network network, loaded;
    network.randomise(9);
    check(saveNetwork(network, path) && loadNetwork(loaded, path), "a saved network loads");
    check(loaded.weights == network.weights, "nothing is lost while saving");
    std::ofstream(path, std::ios::binary) << "DIGITS01 but broken";
    check(!loadNetwork(loaded, path), "a damaged network is refused");
    check(loaded.weights == network.weights, "a refused file changes nothing");

    Mistakes mistakes, copy;
    Scores scores{};
    scores[4] = 0.75f;
    Image image{};
    image[100] = 1.0f;
    mistakes.add(image, 9, scores);
    mistakes.add(image, 4, scores);
    check(mistakes.save(path) && copy.load(path), "saved mistakes load");
    check(copy.total() == 2 && copy.wrong() == 1 && copy.counts[9][4] == 1, "the counts are the same");
    check(copy.examples.size() == 1 && copy.examples[0].image == image && copy.examples[0].confidence == 0.75f,
          "the example is the same");
    std::ofstream(path, std::ios::binary) << "MISSED01";
    check(!copy.load(path), "damaged mistakes are refused");
    std::remove(path.c_str());
    check(!loadNetwork(loaded, path) && !copy.load(path), "missing files are refused");
}

void inkIsScaledAndCentred() {
    std::mt19937 rng(11);
    const Drawing eight = writeDigit(8, 0, rng);
    auto placed = [&](float size, float x, float y) {
        Drawing moved = eight;
        for (Stroke& stroke : moved)
            for (Point& p : stroke) p = {p.x * size + x, p.y * size + y};
        return moved;
    };
    const Image a = renderInk(placed(200, 10, 10), 400), b = renderInk(placed(350, 40, 20), 400);
    float difference = 0.0f, ink = 0.0f, cx = 0.0f, cy = 0.0f;
    for (int k = 0; k < PIXELS; ++k) {
        difference = std::max(difference, std::abs(a[k] - b[k]));
        ink += a[k];
        cx += a[k] * (k % SIDE + 0.5f);
        cy += a[k] * (k / SIDE + 0.5f);
        const int x = k % SIDE, y = k / SIDE;
        if (x == 0 || y == 0 || x == SIDE - 1 || y == SIDE - 1) check(a[k] == 0.0f, "nothing touches the edge");
    }
    check(difference < 0.2f, "size and place don't matter: " + std::to_string(difference));
    check(std::abs(cx / ink - 14.5f) < 0.6f && std::abs(cy / ink - 14.5f) < 0.6f, "the ink is centred like in MNIST");

    float dot = 0.0f;
    for (float value : renderInk({{{50, 50}, {54, 50}}}, 400)) dot += value;
    check(dot > 1.0f && dot < 15.0f, "a short first stroke stays small");
    for (float value : renderInk({}, 400)) check(value == 0.0f, "no ink, no image");
    for (float value : renderInk({{{5, 5}}}, 400)) check(std::isfinite(value), "a single point works");
}

void partsHaveTheRightLength() {
    std::mt19937 rng(13);
    const Drawing four = writeDigit(4, 0, rng);
    const float whole = inkLength(four);
    for (float part : {0.0f, 0.2f, 0.5f, 0.8f, 1.0f})
        check(std::abs(inkLength(firstPart(four, part)) - part * whole) < 1e-3f, "a part has its share of the ink");
    check(firstPart(four, 0.3f).size() == 1 && firstPart(four, 0.99f).size() == 2, "strokes come in order");
}

// Tracing an image and drawing it again must give nearly the same image
void tracingKeepsTheDigit() {
    std::mt19937 rng(17);
    for (int d = 0; d < DIGITS; ++d)
        for (int v = 0; v < variantCount(d); ++v) {
            const Image image = handwritten(d, v, rng);
            const Image again = renderInk(traceStrokes(image), 32.0f);
            float both = 0.0f, either = 0.0f;
            for (int k = 0; k < PIXELS; ++k) {
                both += std::min(image[k], again[k]);
                either += std::max(image[k], again[k]);
            }
            check(both > 0.6f * either, "tracing keeps digit " + std::to_string(d) + " variant " + std::to_string(v) +
                                            ": " + std::to_string(both / either));
        }
    check(traceStrokes(Image{}).empty(), "an empty image has no strokes");
    Image full;
    full.fill(1.0f);
    traceStrokes(full);  // must come to an end
}

void trainedModelReads(const std::string& assets) {
    Reader reader;
    check(reader.load(assets + "/model.bin"), "the trained model loads");
    Mistakes mistakes;
    check(mistakes.load(assets + "/mistakes.bin"), "the list of mistakes loads");
    check(mistakes.total() == 10000 && mistakes.wrong() < 120, "at most 1.2% of the test digits are wrong");
    check(static_cast<int>(mistakes.examples.size()) == mistakes.wrong(), "every mistake has an example");
    for (const auto& e : mistakes.examples) {
        const Reading reading = reader.readImage(e.image);
        check(reading.digit() == e.guess && std::abs(reading.confidence() - e.confidence) < 0.02f,
              "model and mistakes belong together");
    }

    check(reader.read({}, 500).empty && reader.read({{{10, 10}, {12, 10}}}, 500).empty, "a dot is no guess");

    std::mt19937 rng(99);
    int right = 0, count = 0;
    for (int d = 0; d < DIGITS; ++d)
        for (int v = 0; v < variantCount(d); ++v)
            for (int k = 0; k < 40; ++k, ++count) {
                const Reading reading = reader.read(distort(writeDigit(d, v, rng), rng), 1.4f);
                right += reading.digit() == d;
            }
    check(right >= 0.97 * count, "reads handwriting: " + std::to_string(right) + " of " + std::to_string(count));

    // The first bit of a line could become nearly anything
    const Reading start = reader.read({{{200, 100}, {200, 180}}}, 500, false);
    check(!start.empty && start.confidence() < 0.9f, "stays unsure at first: " + std::to_string(start.confidence()));
    const Reading one = reader.read({{{200, 100}, {198, 400}}}, 500, true);
    check(one.digit() == 1 && one.confidence() > 0.9f, "a finished line is a 1: " + std::to_string(one.confidence()));

    const Reading seven = reader.read(writeDigit(7, 2, rng), 1.4f);
    const Image influence = reader.influence(seven, 7);
    float strongest = 0.0f;
    for (int k = 0; k < PIXELS; ++k) {
        check(std::abs(influence[k]) <= 1.0f, "influence stays in range");
        if (seven.seen[k] == 0.0f) check(influence[k] == 0.0f, "only ink has influence");
        strongest = std::max(strongest, influence[k]);
    }
    check(strongest > 0.5f, "something speaks for the 7");
}
}  // namespace

int main(int argc, char** argv) {
    slopesAreCorrect();
    probabilitiesAddUp();
    trainingLearnsAndRepeats();
    filesSurvive();
    inkIsScaledAndCentred();
    partsHaveTheRightLength();
    tracingKeepsTheDigit();
    trainedModelReads(argc > 1 ? argv[1] : "assets");
    return finish("model");
}
