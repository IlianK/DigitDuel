// Tests of the rules, with made-up readings instead of a real model
#include "check.h"
#include "game/duel.h"

namespace {
using Phase = Duel::Phase;
using Side = Duel::Side;
constexpr float FRAME = 1.0f / 64;

Reading sure(int digit, float confidence) {
    Reading reading;
    reading.empty = false;
    reading.scores.fill((1.0f - confidence) / (DIGITS - 1));
    reading.scores[digit] = confidence;
    return reading;
}

void run(Duel& duel, float seconds, const Reading& reading, bool penDown = true) {
    for (float t = 0.0f; t < seconds; t += FRAME) duel.update(FRAME, reading, penDown);
}

int other(int digit) { return (digit + 1) % DIGITS; }

Duel ready(std::mt19937& rng, int level = 1) {
    Duel duel(level, rng);
    run(duel, Duel::GET_READY, {});
    return duel;
}

void duelRounds() {
    std::mt19937 rng(3);
    {
        Duel duel(1, rng);
        duel.guess(duel.secret());
        run(duel, Duel::GET_READY - 0.1f, sure(duel.secret(), 1.0f));
        check(duel.phase() == Phase::Ready && duel.yourGuess() < 0, "no guessing before the pen starts");
        check(duel.drawingTime() == 0.0f, "the pen waits too");
        run(duel, 0.1f + FRAME, {});
        check(duel.phase() == Phase::Drawing && duel.drawingTime() < 0.1f, "then the clock starts at zero");
    }
    {
        Duel duel = ready(rng);
        duel.guess(duel.secret());
        check(duel.phase() == Phase::Result && duel.roundWinner() == Side::You && duel.points(Side::You) == 1,
              "the first right guess wins");
        run(duel, 5.0f, sure(duel.secret(), 1.0f));
        check(duel.points(Side::Model) == 0, "the model comes too late");
    }
    {
        Duel duel = ready(rng);
        run(duel, duel.level().think - 0.1f, sure(duel.secret(), 1.0f));
        check(duel.phase() == Phase::Drawing, "the model needs time to think");
        run(duel, 0.2f, sure(duel.secret(), 1.0f));
        check(duel.phase() == Phase::Result && duel.roundWinner() == Side::Model, "then it wins");
    }
    {
        Duel duel = ready(rng);
        for (int k = 0; k < 20; ++k) run(duel, duel.level().think / 2, sure(k % 2 ? 3 : 5, 1.0f));
        check(duel.modelGuess() < 0, "changing its mind starts the thinking again");
    }
    {
        Duel duel = ready(rng);
        run(duel, 5.0f, sure(duel.secret(), duel.level().sure - 0.05f));
        check(duel.modelGuess() < 0, "unsure while the pen moves: the model waits");
        run(duel, Duel::PATIENCE + duel.level().think + 0.1f, sure(duel.secret(), 0.4f), false);
        check(duel.modelGuess() == duel.secret(), "the pen rests: the model guesses anyway");
    }
    {
        Duel duel = ready(rng);
        run(duel, Duel::PATIENCE + 3.0f, {}, false);
        check(duel.modelGuess() < 0, "an empty paper is never guessed");
    }
    {
        Duel duel = ready(rng);
        duel.guess(other(duel.secret()));
        check(duel.phase() == Phase::Drawing, "after a wrong guess the model may go on");
        duel.guess(duel.secret());
        check(duel.phase() == Phase::Drawing, "there is no second guess");
        run(duel, 1.0f, sure(duel.secret(), 1.0f));
        check(duel.roundWinner() == Side::Model, "and win");
    }
    {
        Duel duel = ready(rng);
        run(duel, 1.0f, sure(other(duel.secret()), 1.0f));
        check(duel.phase() == Phase::Drawing && duel.modelGuess() == other(duel.secret()), "the model can be wrong");
        run(duel, 1.0f, sure(duel.secret(), 1.0f));
        check(duel.phase() == Phase::Drawing, "it doesn't get a second guess either");
        duel.guess(duel.secret());
        check(duel.roundWinner() == Side::You, "you may still win");
    }
    {
        Duel duel = ready(rng);
        run(duel, 1.0f, sure(other(duel.secret()), 1.0f));
        duel.guess(other(duel.secret()));
        check(duel.phase() == Phase::Result && duel.roundWinner() == Side::Nobody, "both wrong: no point");
    }
    {
        Duel duel = ready(rng);
        run(duel, Duel::ROUND_TIME + FRAME, {});
        check(duel.phase() == Phase::Result && duel.roundWinner() == Side::Nobody, "time is up: no point");
    }
}

void duelEndsAtTheGoal() {
    std::mt19937 rng(4);
    Duel duel(2, rng);
    int last = -1;
    for (int k = 0; k < 2 * Duel::GOAL - 1; ++k) {
        check(duel.secret() != last && duel.secret() >= 0 && duel.secret() < DIGITS, "never the same digit twice");
        last = duel.secret();
        run(duel, Duel::GET_READY, {});
        if (k % 2 == 0)
            duel.guess(duel.secret());
        else
            run(duel, 1.0f, sure(duel.secret(), 1.0f));
        if (k < 2 * Duel::GOAL - 2) check(duel.phase() == Phase::Result, "nobody has won yet");
        duel.nextRound();
    }
    check(duel.phase() == Phase::Over && duel.points(Side::You) == Duel::GOAL &&
              duel.points(Side::Model) == Duel::GOAL - 1, "the duel ends at the goal and stays over");
}
}  // namespace

int main() {
    duelRounds();
    duelEndsAtTheGoal();
    return finish("game");
}
