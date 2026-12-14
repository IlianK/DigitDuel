#include "duel.h"

const std::array<Duel::Level, 3> Duel::LEVELS = {{
    {"Relaxed", 0.97f, 0.9f},
    {"Normal", 0.9f, 0.5f},
    {"Sharp", 0.8f, 0.15f},
}};

Duel::Duel(int level, std::mt19937& rng) : rng_(rng), level_(level) { nextRound(); }

void Duel::nextRound() {
    if (round_ > 0 && phase_ != Phase::Result) return;
    // Never the same digit twice in a row
    const int shift = std::uniform_int_distribution<int>(1, DIGITS - 1)(rng_);
    secret_ = secret_ < 0 ? std::uniform_int_distribution<int>(0, DIGITS - 1)(rng_) : (secret_ + shift) % DIGITS;
    ++round_;
    phase_ = Phase::Ready;
    winner_ = Side::Nobody;
    yourGuess_ = modelGuess_ = idea_ = -1;
    time_ = idle_ = ideaAge_ = 0.0f;
}

void Duel::guess(int digit) {
    if (phase_ != Phase::Drawing || yourGuess_ >= 0) return;
    yourGuess_ = digit;
    if (digit == secret_)
        endRound(Side::You);
    else if (modelGuess_ >= 0)
        endRound(Side::Nobody);
}

void Duel::update(float seconds, const Reading& reading, bool penDown) {
    if (phase_ == Phase::Ready) {
        time_ += seconds;
        if (time_ < GET_READY) return;
        time_ = 0.0f;
        phase_ = Phase::Drawing;
        return;
    }
    if (phase_ != Phase::Drawing) return;
    time_ += seconds;
    idle_ = penDown ? 0.0f : idle_ + seconds;

    if (modelGuess_ < 0) {
        const bool speaksUp = !reading.empty && (reading.confidence() >= level().sure || idle_ >= PATIENCE);
        const int idea = speaksUp ? reading.digit() : -1;
        ideaAge_ = idea >= 0 && idea == idea_ ? ideaAge_ + seconds : 0.0f;
        idea_ = idea;
        if (idea_ >= 0 && ideaAge_ >= level().think) {
            modelGuess_ = idea_;
            if (modelGuess_ == secret_) {
                endRound(Side::Model);
                return;
            }
            if (yourGuess_ >= 0) {
                endRound(Side::Nobody);
                return;
            }
        }
    }
    if (time_ >= ROUND_TIME) endRound(Side::Nobody);
}

void Duel::endRound(Side winner) {
    winner_ = winner;
    yourPoints_ += winner == Side::You;
    modelPoints_ += winner == Side::Model;
    phase_ = std::max(yourPoints_, modelPoints_) >= GOAL ? Phase::Over : Phase::Result;
}
