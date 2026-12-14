// Tests of the drawing agent, with the trained model as its teacher
#include "agent/pen.h"
#include "agent/studio.h"
#include "agent/tactics.h"
#include "check.h"
#include "model/parallel.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <functional>
#include <sstream>

namespace {
constexpr float CHEAP = Studio::INK_COSTS[1], EXPENSIVE = Studio::INK_COSTS[2];

std::vector<Artist> trained(const Reader& reader, float inkCost, int rounds, std::uint32_t seed) {
    std::vector<Artist> artists;
    for (int d = 0; d < DIGITS; ++d) artists.emplace_back(d, seed + d);
    inParallel(DIGITS, [&](int d) {
        Reader own = reader;
        for (int k = 0; k < rounds; ++k) artists[d].practise(own, inkCost);
    });
    return artists;
}

float totalInk(const std::vector<Artist>& artists) {
    float sum = 0.0f;
    for (const Artist& a : artists) sum += inkLength(a.current().drawing);
    return sum;
}

float difference(const Drawing& a, const Drawing& b) {
    const Image x = renderInk(a, Artist::PAPER), y = renderInk(b, Artist::PAPER);
    float sum = 0.0f;
    for (int k = 0; k < PIXELS; ++k) sum += std::abs(x[k] - y[k]);
    return sum;
}

void learnsToDraw(Reader& reader) {
    int before = 0, after = 0;
    for (std::uint32_t seed : {1u, 50u}) {
        for (int d = 0; d < DIGITS; ++d)
            before += reader.read(Artist(d, seed + d).current().drawing, Artist::PAPER).digit() == d;
        for (const Artist& a : trained(reader, CHEAP, Studio::ENOUGH, seed)) {
            const Reading reading = reader.read(a.current().drawing, Artist::PAPER);
            after += reading.digit() == a.digit() && reading.confidence() > 0.9f;
            check(a.rounds() == Studio::ENOUGH && a.attempts().size() == Artist::SHOWN, "rounds and attempts are kept");
            check(a.history().back() > a.history().front(), "its attempts get better");
        }
    }
    check(before <= 7, "scribbles are rarely readable: " + std::to_string(before));
    check(after >= 19, "nearly all digits are readable after training: " + std::to_string(after) + " of 20");
}

void paysForInk(const Reader& reader) {
    const float free = totalInk(trained(reader, 0.0f, 60, 7));
    const float expensive = totalInk(trained(reader, EXPENSIVE, 60, 7));
    check(expensive < 0.7f * free, "expensive ink makes drawings shorter");
}

void listensToPeople(Reader& reader) {
    Artist artist(3, 11);
    for (int k = 0; k < Studio::ENOUGH; ++k) artist.practise(reader, CHEAP);
    const Drawing old = artist.current().drawing;
    artist.reject();
    check(artist.rejections() == 1 && artist.rounds() == 0, "a rejected drawing means starting again");
    for (int k = 0; k < 100; ++k) artist.practise(reader, CHEAP);
    check(artist.current().reward.taste > -2.0f, "it stays away from the rejected drawing");
    check(difference(old, artist.current().drawing) > 25.0f, "and draws something else");

    const Artist::Attempt favourite = artist.attempts().front();
    artist.like(favourite);
    check(artist.likes() == 1 && difference(favourite.drawing, artist.current().drawing) < 0.01f, "a liked attempt is the new start");
    for (int k = 0; k < 30; ++k) artist.practise(reader, CHEAP);
    check(artist.current().reward.taste > 2.0f, "it stays close to the liked drawing");
    artist.startOver();
    check(artist.likes() + artist.rejections() == 0, "starting over forgets all opinions");
}

void knowsWhenToRest(Reader& reader) {
    Artist artist(1, 5);
    int rounds = 0;
    while (!artist.settled() && rounds <= Artist::LONGEST) artist.practise(reader, CHEAP), ++rounds;
    check(artist.settled(), "an artist rests at some point");
    artist.wakeUp();
    check(!artist.settled(), "and can be woken up");
}

void savesArtists(Reader& reader) {
    Artist artist(2, 3);
    for (int k = 0; k < 25; ++k) artist.practise(reader, CHEAP);
    artist.likeCurrent();
    std::stringstream out;
    artist.save(out);
    const std::string bytes = out.str();

    Artist copy(2, 99);
    std::stringstream in(bytes);
    check(copy.load(in), "an artist can be loaded");
    check(difference(copy.current().drawing, artist.current().drawing) < 1e-4f && copy.rounds() == 25 && copy.likes() == 1,
          "and is the same as before");
    for (std::size_t length : {std::size_t(0), std::size_t(50), std::size_t(200), bytes.size() - 1}) {
        Artist other(2, 99);
        const Drawing before = other.current().drawing;
        std::stringstream broken(bytes.substr(0, length));
        check(!other.load(broken) && difference(before, other.current().drawing) < 1e-6f, "half a file changes nothing");
    }
    Artist other(2, 99);
    std::stringstream nonsense(std::string(bytes.size(), '\xff'));
    check(!other.load(nonsense), "nonsense is refused");
}

void waitFor(const std::function<bool()>& done) {
    const auto start = std::chrono::steady_clock::now();
    while (!done() && std::chrono::steady_clock::now() - start < std::chrono::seconds(60))
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
}

void studioWorksInTheBackground(const Reader& reader) {
    const std::string path = "test_studio.tmp";
    std::remove(path.c_str());
    Drawing five;
    {
        Studio studio(reader, path, 1);
        check(studio.prepared() == 0.0f && studio.attempts() == 0, "nothing is learned at first");
        studio.prepare();
        waitFor([&] { return studio.prepared() >= 1.0f; });
        check(studio.prepared() >= 1.0f, "all digits get prepared");
        for (int d = 0; d < DIGITS; ++d) check(studio.artist(d).rounds() == Studio::ENOUGH, "and then it stops");

        studio.reject(4);
        check(studio.artist(4).rounds() == 0 && studio.prepared() < 1.0f, "a rejected digit needs new practice");
        studio.setRunning(true);
        waitFor([&] { return studio.artist(4).rounds() >= 5; });
        studio.like(4, studio.artist(4).attempts().front());
        studio.setInk(2);
        check(studio.artist(4).likes() == 1, "opinions aren't lost while it works");
        waitFor([&] { return studio.artist(4).rounds() >= 10; });
        check(studio.artist(4).likes() == 1 && studio.artist(4).rejections() == 1, "nor afterwards");
        studio.setRunning(false);
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        const long still = studio.version();
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        check(studio.version() == still, "it can be paused");
        five = studio.artist(5).current().drawing;
    }
    {
        Studio studio(reader, path, 2);
        check(studio.ink() == 2 && difference(five, studio.artist(5).current().drawing) < 1e-4f, "the next game goes on from there");
        studio.startOver();
        check(studio.attempts() == 0 && studio.artist(5).rounds() == 0, "starting over clears everything");
    }
    std::ofstream(path) << "nonsense";
    check(Studio(reader, path, 3).prepared() == 0.0f, "a damaged file is ignored");
    std::remove(path.c_str());
}

void reordersStrokes() {
    const Drawing drawing = {{{0.2f, 0.0f}, {0.5f, 0.2f}, {0.2f, 0.4f}}, {{0.1f, 0.6f}, {0.5f, 0.8f}, {0.3f, 1.0f}}};
    const float ink = inkLength(drawing);
    const Drawing top = reorder(drawing, Tactic::Top), bottom = reorder(drawing, Tactic::Bottom),
                  middle = reorder(drawing, Tactic::Middle);
    for (const Drawing& d : {top, bottom, middle}) {
        check(std::abs(inkLength(d) - ink) < 1e-4f, "no ink is lost or added");
        Placement before, after;
        renderInk(drawing, Artist::PAPER, PEN_RADIUS, &before);
        renderInk(d, Artist::PAPER, PEN_RADIUS, &after);
        check(std::abs(before.scale - after.scale) < 1e-4f && std::hypot(before.dx - after.dx, before.dy - after.dy) < 0.4f,
              "the finished drawing is at the same place, give or take half a pixel");
    }
    check(top.front().front().y < 0.01f, "from the top");
    check(bottom.front().front().y > 0.99f, "from the bottom");
    check(middle.size() == 4, "from the middle in both directions");
    for (int k = 0; k < 4; k += 2)
        check(std::hypot(middle[k].front().x - middle[k + 1].front().x, middle[k].front().y - middle[k + 1].front().y) < 1e-6f,
              "both halves start at the same place");
    check(reorder({}, Tactic::Middle).empty() && reorder({{{0, 0}}}, Tactic::Top).empty(), "nothing to draw is fine");
}

void penTakesItsTime() {
    const Drawing drawing = {{{0, 0}, {0, 1}}, {{1, 0}, {1, 1}}};
    const Pen pen(drawing);
    const float stroke = 1.0f / Pen::SPEED;
    check(std::abs(pen.duration() - 2 * stroke - Pen::LIFT) < 1e-4f, "two strokes and a pause");
    check(pen.after(0.0f).empty() && pen.isDown(0.0f), "starts with nothing");
    check(std::abs(inkLength(pen.after(stroke / 2)) - 0.5f) < 1e-3f, "half a stroke in half the time");
    check(!pen.isDown(stroke + Pen::LIFT / 2) && pen.after(stroke + Pen::LIFT / 2).size() == 1, "lifts in between");
    check(pen.isDown(stroke + Pen::LIFT + 0.1f) && !pen.isDown(pen.duration() + 0.01f), "down again, then finished");
    check(std::abs(inkLength(pen.after(100.0f)) - 2.0f) < 1e-3f, "everything is drawn in the end");
    check(Pen().after(1.0f).empty() && !Pen().isDown(0.0f), "an empty pen draws nothing");
}

// An imaginary player who sees one way of drawing more easily than the others
void learnsWhatHelpsYou() {
    for (int favourite = 0; favourite < TACTICS; ++favourite) {
        int picked = 0, all = 0;
        for (std::uint32_t seed = 0; seed < 40; ++seed) {
            std::mt19937 rng(seed);
            TacticLearner learner;
            for (int k = 0; k < 90; ++k) {
                const int digit = k % DIGITS;
                const Tactic tactic = learner.choose(digit, rng);
                const float chance = static_cast<int>(tactic) == favourite ? 0.8f : 0.3f;
                learner.learn(digit, tactic, std::uniform_real_distribution<float>(0, 1)(rng) < chance);
                if (k >= 45) {
                    ++all;
                    picked += static_cast<int>(tactic) == favourite;
                }
            }
        }
        check(picked > 0.7f * all, "it finds the best way: " + std::to_string(100 * picked / all) + "% of the rounds");
    }
    const std::string path = "test_tactics.tmp";
    TacticLearner learner;
    check(std::abs(learner.value(Tactic::Top) - 0.5f) < 1e-6f, "starts without an opinion");
    for (int k = 0; k < 10; ++k) learner.learn(3, Tactic::Bottom, true);
    check(learner.save(path), "can be saved");
    TacticLearner again;
    check(again.load(path) && again.rounds(Tactic::Bottom) == 10 && again.value(3, Tactic::Bottom) > 0.9f, "and loaded");
    std::ofstream(path) << "3 7 nonsense";
    check(!again.load(path) && again.rounds(Tactic::Bottom) == 10, "a damaged file changes nothing");
    std::remove(path.c_str());
}
}  // namespace

int main(int argc, char** argv) {
    Reader reader;
    if (!reader.load((argc > 1 ? std::string(argv[1]) : std::string("assets")) + "/model.bin")) {
        std::printf("usage: test_agent <assets folder>\n");
        return 1;
    }
    learnsToDraw(reader);
    paysForInk(reader);
    inParallel(3, [&](int part) {  // each of them takes a while on a single core
        Reader own = reader;
        if (part == 0) listensToPeople(own);
        if (part == 1) knowsWhenToRest(own);
        if (part == 2) savesArtists(own);
    });
    studioWorksInTheBackground(reader);
    reordersStrokes();
    penTakesItsTime();
    learnsWhatHelpsYou();
    return finish("agent");
}
