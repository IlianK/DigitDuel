#pragma once

#include "model/ink.h"

#include <array>
#include <random>
#include <string>

// Where the agent starts a drawing in a duel
enum class Tactic { Top, Bottom, Middle };
constexpr int TACTICS = 3;
std::string tacticName(Tactic tactic);

// The same drawing, with its strokes drawn in another order and direction
Drawing reorder(const Drawing& drawing, Tactic tactic);

// Learns from the rounds of a duel which tactic lets you see the digit before the model
// does. Mostly picks what worked, and sometimes something it knows little about.
class TacticLearner {
public:
    Tactic choose(int digit, std::mt19937& rng) const;
    void learn(int digit, Tactic tactic, bool won);

    // Expected share of rounds won, for one digit or overall
    float value(int digit, Tactic tactic) const;
    float value(Tactic tactic) const;
    int rounds(Tactic tactic) const;

    bool save(const std::string& path) const;
    bool load(const std::string& path);

private:
    struct Count {
        int rounds = 0;
        int won = 0;
    };
    std::array<std::array<Count, TACTICS>, DIGITS> counts_{};

    Count sum(Tactic tactic) const;
};
