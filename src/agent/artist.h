#pragma once

#include "model/reader.h"

#include <iosfwd>
#include <random>
#include <vector>

// Learns to draw one digit by trial and error. Nobody shows it a digit: it only gets a
// reward for every attempt, and its next attempts look more like the best ones.
class Artist {
public:
    // The corner points of two pen strokes, and whether the second one is used
    using Shape = std::vector<float>;

    struct Reward {
        float read = 0.0f;   // the model recognises the digit, at most MOST_FOR_READING
        float ink = 0.0f;    // what the ink costs, 0 or less
        float taste = 0.0f;  // how much it looks like drawings people liked or rejected
        float total() const { return read + ink + taste; }
    };
    struct Attempt {
        Shape shape;
        Drawing drawing;
        Reward reward;
    };

    static constexpr int ATTEMPTS = 64;  // per round
    static constexpr int SHOWN = 6;
    static constexpr float PAPER = 1.4f;  // drawings fill the square from 0 to 1
    static constexpr float MOST_FOR_READING = 6.0f;
    static constexpr int LONGEST = 400;  // rounds until it takes a break

    Artist(int digit, std::uint32_t seed);

    // One round: tries ATTEMPTS variations and moves towards the best ones
    void practise(Reader& reader, float inkCost);

    void like(const Attempt& attempt);  // a person can read this one
    void likeCurrent();
    void reject();    // nobody can read this: starts again and stays away from it
    void startOver(); // forgets everything, the opinions of people too
    void wakeUp();    // tries bigger changes again, because the rules have changed

    int digit() const { return digit_; }
    const Attempt& current() const { return current_; }
    // Some attempts of the last round, the best first
    const std::vector<Attempt>& attempts() const { return shown_; }
    // How sure the model was of the attempts, for every round since the last start
    const std::vector<float>& history() const { return history_; }
    int rounds() const { return static_cast<int>(history_.size()); }
    bool settled() const;  // nothing changes any more
    int likes() const;
    int rejections() const;

    void save(std::ostream& out) const;
    bool load(std::istream& in);

private:
    struct Opinion {
        Image look{};
        bool good = false;
    };

    int digit_;
    std::mt19937 rng_;
    Shape middle_, spread_;  // the average shape and how far attempts stray from it
    Attempt current_;
    std::vector<Attempt> shown_;
    std::vector<float> history_;
    int breakAt_ = LONGEST;
    std::vector<Opinion> opinions_;

    void scribble();
    void addOpinion(const Drawing& drawing, bool good);
    Reward judge(const Drawing& drawing, Reader& reader, float inkCost, std::mt19937& rng, float* sure) const;
    float taste(const Drawing& drawing) const;
};

// The strokes of a shape, scaled to fill the square from 0 to 1
Drawing drawShape(const Artist::Shape& shape);
