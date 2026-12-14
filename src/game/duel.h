#pragma once

#include "model/reader.h"

#include <random>
#include <string>

// You against the model: an agent draws a secret digit, and whoever names it first gets
// the point. A wrong guess costs the rest of the round.
class Duel {
public:
    enum class Phase { Ready, Drawing, Result, Over };
    enum class Side { Nobody, You, Model };

    struct Level {
        std::string name;
        float sure;   // the model speaks up once it is this sure,
        float think;  // after this many seconds
    };
    static const std::array<Level, 3> LEVELS;

    static constexpr int GOAL = 5;               // points needed to win
    static constexpr float ROUND_TIME = 12.0f;
    static constexpr float GET_READY = 1.0f;     // before the pen starts
    static constexpr float PATIENCE = 1.5f;      // if the pen rests this long, the model just guesses

    Duel(int level, std::mt19937& rng);

    void update(float seconds, const Reading& reading, bool penDown);
    void guess(int digit);  // yours
    void nextRound();

    Phase phase() const { return phase_; }
    const Level& level() const { return LEVELS[level_]; }
    int secret() const { return secret_; }
    int round() const { return round_; }
    int points(Side side) const { return side == Side::You ? yourPoints_ : modelPoints_; }
    Side roundWinner() const { return winner_; }
    int yourGuess() const { return yourGuess_; }  // -1 = none yet
    int modelGuess() const { return modelGuess_; }
    float drawingTime() const { return phase_ == Phase::Ready ? 0.0f : time_; }
    float timeLeft() const { return ROUND_TIME - time_; }

private:
    std::mt19937& rng_;
    int level_;
    Phase phase_ = Phase::Ready;
    Side winner_ = Side::Nobody;
    int round_ = 0;
    int secret_ = -1;
    int yourPoints_ = 0, modelPoints_ = 0;
    int yourGuess_ = -1, modelGuess_ = -1;
    float time_ = 0.0f, idle_ = 0.0f;
    int idea_ = -1;  // what the model is about to say
    float ideaAge_ = 0.0f;

    void endRound(Side winner);
};
