#include "duelscreen.h"

#include "model/handwriting.h"

using Phase = Duel::Phase;
using Side = Duel::Side;

namespace {
constexpr Rect SHEET{24, 84, 500, 500};
constexpr float SIDE_X = 560, SIDE_W = 416;
constexpr float SCALE = SHEET.w / Artist::PAPER;
constexpr float PEN = 11.0f;
constexpr float REST = 0.35f;  // longer than the agent needs between two strokes

std::string quoted(int guess) { return guess < 0 ? "nothing" : std::to_string(guess); }
}  // namespace

DuelScreen::DuelScreen(App& app)
    : Screen(app),
      next_{{SIDE_X, 600, 200, 56}, "Next round", "Space"},
      again_{{SIDE_X, 600, 200, 56}, "Play again", "Space"},
      reject_{{SIDE_X + 216, 600, 200, 56}, "Unreadable!", "R"} {
    for (int i = 0; i < 3; ++i)
        levels_[i] = {{70 + i * 296.0f, 330, 268, 56}, Duel::LEVELS[i].name, std::to_string(i + 1)};
    for (int d = 0; d < DIGITS; ++d) numbers_[d] = {{SHEET.x + d * 50.5f, 604, 45.5f, 48}, std::to_string(d), ""};
    app_.studio->prepare();
}

void DuelScreen::start(int level) {
    if (!ready()) return;
    duel_.emplace(level, app_.rng);
    newDrawing();
}

void DuelScreen::newDrawing() {
    const int digit = duel_->secret();
    tactic_ = app_.tactics.choose(digit, app_.rng);
    const Drawing learned = app_.studio->artist(digit).current().drawing;
    whole_ = reorder(distort(learned, app_.rng), tactic_);
    pen_ = Pen(whole_);
    shown_.clear();
    reading_ = {};
    lifted_ = 0.0f;
    learned_ = rejected_ = false;
}

void DuelScreen::advance() {
    if (!duel_ || !ready()) return;
    if (duel_->phase() == Phase::Result) {
        duel_->nextRound();
        newDrawing();
    } else if (duel_->phase() == Phase::Over) {
        app_.open<DuelScreen>();
    }
}

void DuelScreen::reject() {
    if (!learned_ || rejected_) return;
    rejected_ = true;
    app_.studio->reject(duel_->secret());
    app_.studio->prepare();
}

void DuelScreen::learn() {
    learned_ = true;
    app_.tactics.learn(duel_->secret(), tactic_, duel_->roundWinner() == Side::You);
    app_.tactics.save(app_.tacticsPath);
}

void DuelScreen::press(float x, float y) {
    if (backButton().hit(x, y)) {
        app_.openMenu();
        return;
    }
    if (!duel_) {
        for (int i = 0; i < 3; ++i)
            if (levels_[i].hit(x, y)) {
                start(i);
                return;
            }
        return;
    }
    if (learned_) {
        if (next_.hit(x, y)) advance();
        if (reject_.hit(x, y)) reject();
        return;
    }
    for (int d = 0; d < DIGITS; ++d)
        if (numbers_[d].hit(x, y)) duel_->guess(d);
}

void DuelScreen::key(SDL_Keycode key) {
    if (key == SDLK_ESCAPE) app_.openMenu();
    const int number = digitKey(key);
    if (!duel_) {
        if (number >= 1 && number <= 3) start(number - 1);
        return;
    }
    if (number >= 0) duel_->guess(number);
    if (key == SDLK_SPACE || key == SDLK_RETURN) advance();
    if (key == SDLK_r) reject();
}

void DuelScreen::update(float seconds) {
    if (!duel_ || learned_) return;
    const bool drawing = duel_->phase() == Phase::Drawing;
    const bool down = drawing && pen_.isDown(duel_->drawingTime());
    if (drawing) {
        const bool rested = lifted_ >= REST;
        lifted_ = down ? 0.0f : lifted_ + seconds;
        if (down || (lifted_ >= REST) != rested || reading_.empty) {
            shown_ = pen_.after(duel_->drawingTime());
            reading_ = app_.reader.read(shown_, Artist::PAPER, lifted_ >= REST);
        }
    }
    duel_->update(seconds, reading_, down);
    if (duel_->phase() == Phase::Result || duel_->phase() == Phase::Over) learn();
}

void DuelScreen::drawTactics(Painter& painter, float x, float y, float width) {
    for (int t = 0; t < TACTICS; ++t) {
        const Tactic tactic = static_cast<Tactic>(t);
        const bool used = learned_ && tactic == tactic_;
        const int rounds = app_.tactics.rounds(tactic);
        painter.text(tacticName(tactic), x, y, 15, used ? ACCENT : GRAY);
        const Rect track{x + 150, y + 5, width - 260, 10};
        painter.fill(track, mix(PANEL, LINE, 0.6f), 5);
        if (rounds > 0)
            painter.fill({track.x, track.y, std::max(track.w * app_.tactics.value(tactic), track.h), track.h}, used ? ACCENT : DIM, 5);
        painter.text(rounds == 0 ? "not tried yet" : std::to_string(rounds) + (rounds == 1 ? " round" : " rounds"), x + width, y, 14, DIM,
                     Align::Right);
        y += 28;
    }
}

void DuelScreen::drawLevels(Painter& painter) {
    drawHeader(painter, app_.mouse, "Duel", "You against the model");
    const char* const lines[] = {"The agent draws a secret digit, the way it has learned in Training.",
                                 "Press the right number key before the model names the digit.",
                                 "A wrong guess costs the round, for you and for the model. First to 5 points wins."};
    float y = 116;
    for (const char* line : lines) {
        painter.text(line, VIEW_W / 2, y, 18, GRAY, Align::Center);
        y += 36;
    }
    const bool go = ready();
    painter.text(go ? "How quick should the model be?" : "The agent is still practising…", VIEW_W / 2, 268, 22, TEXT, Align::Center, true);
    for (int i = 0; i < 3; ++i) {
        levels_[i].draw(painter, app_.mouse, go && i == 1, go);
        const Duel::Level& level = Duel::LEVELS[i];
        painter.text("speaks up when " + percent(level.sure) + " sure", levels_[i].rect.x + levels_[i].rect.w / 2, 396, 14, GRAY,
                     Align::Center);
    }
    if (!go) {
        const Rect bar{300, 440, 400, 10};
        painter.fill(bar, PANEL, 5);
        painter.fill({bar.x, bar.y, std::max(bar.w * app_.studio->prepared(), bar.h), bar.h}, ACCENT, 5);
    }

    painter.frame({200, 470, 600, 196}, PANEL, PANEL, 12.0f);
    painter.text("The agent is on your side", 224, 486, 18, TEXT, Align::Left, true);
    painter.text("It gets a reward whenever you are faster than the model, and", 224, 516, 14, GRAY);
    painter.text("learns which way of drawing helps you most:", 224, 536, 14, GRAY);
    drawTactics(painter, 224, 570, 552);
}

void DuelScreen::drawResult(Painter& painter) {
    const float x = SIDE_X;
    const Side winner = duel_->roundWinner();
    const bool over = duel_->phase() == Phase::Over;
    std::string headline = winner == Side::You ? "Your point!" : winner == Side::Model ? "The model's point" : "Nobody's point";
    if (over) headline = winner == Side::You ? "You beat the model!" : "The model wins the duel";
    painter.text(headline, x, 222, 28, winner == Side::You ? ACCENT : TEXT, Align::Left, true);
    painter.text(std::to_string(duel_->secret()), x, 264, 70, TEXT, Align::Left, true);
    painter.text("You said " + quoted(duel_->yourGuess()), x + 80, 284, 17, GRAY);
    painter.text("The model said " + quoted(duel_->modelGuess()), x + 80, 312, 17, GRAY);

    painter.text("What the agent has learned", x, 376, 17, TEXT, Align::Left, true);
    painter.text(winner == Side::You ? "You were faster, so it will do this more often:"
                                     : "You weren't faster, so it will do this less often:",
                 x, 402, 14, GRAY);
    drawTactics(painter, x, 434, SIDE_W);

    const bool go = ready();
    if (rejected_)
        painter.text(go ? "It found another way to draw " + aDigit(duel_->secret()) : "It's learning a new " + std::to_string(duel_->secret()) + "…",
                     x, 552, 15, ACCENT);
    else
        painter.text("Hard to read even now? Let it learn another way:", x, 552, 14, DIM);
    (over ? again_ : next_).draw(painter, app_.mouse, go, go);
    reject_.draw(painter, app_.mouse, false, !rejected_);
}

void DuelScreen::drawSide(Painter& painter) {
    const Rect cards[] = {{SIDE_X, 84, 202, 112}, {SIDE_X + 214, 84, 202, 112}};
    const Side sides[] = {Side::You, Side::Model};
    for (int i = 0; i < 2; ++i) {
        const bool won = learned_ && duel_->roundWinner() == sides[i];
        painter.frame(cards[i], PANEL, won ? ACCENT : LINE, 12.0f, won ? 2.5f : 1.5f);
        painter.text(i == 0 ? "You" : "Model", cards[i].x + 101, cards[i].y + 12, 17, GRAY, Align::Center);
        painter.text(std::to_string(duel_->points(sides[i])), cards[i].x + 101, cards[i].y + 36, 50, won ? ACCENT : TEXT,
                     Align::Center, true);
    }
    if (learned_) {
        drawResult(painter);
        return;
    }

    const float x = SIDE_X;
    const bool out = duel_->yourGuess() >= 0;
    painter.text(out ? "Not " + aDigit(duel_->yourGuess()) + ", you're out" : "Which digit? Press 0–9", x, 230, 24, out ? DANGER : TEXT,
                 Align::Left, true);

    // How sure the model is, but not of what
    const bool modelOut = duel_->modelGuess() >= 0;
    painter.text(modelOut ? "The model said " + quoted(duel_->modelGuess()) + ". Wrong!" : "How sure the model is", x, 296, 17,
                 modelOut ? ACCENT : GRAY);
    const Rect bar{x, 326, SIDE_W, 20};
    painter.fill(bar, PANEL, 10);
    if (!modelOut) {
        const float sure = reading_.confidence();
        if (sure > 0.0f)
            painter.fill({bar.x, bar.y, std::max(bar.w * sure, bar.h), bar.h}, sure >= duel_->level().sure ? DANGER : FOR, 10);
        painter.fill({bar.x + bar.w * duel_->level().sure - 1, bar.y - 5, 2, bar.h + 10}, TEXT);
    }
    const float left = duel_->phase() == Phase::Ready ? Duel::ROUND_TIME : std::max(duel_->timeLeft(), 0.0f);
    painter.text("Time left", x, 380, 17, GRAY);
    painter.text(seconds(left), x, 402, 30, left < 5 ? DANGER : TEXT, Align::Left, true);
}

void DuelScreen::draw(Painter& painter) {
    if (!duel_) {
        drawLevels(painter);
        return;
    }
    drawHeader(painter, app_.mouse, "Duel", "Round " + std::to_string(duel_->round()) + " · " + duel_->level().name);
    painter.frame(SHEET, PAPER, duel_->phase() == Phase::Drawing ? ACCENT : LINE, 14.0f, 2.0f);
    if (duel_->phase() == Phase::Ready) painter.text("Get ready…", SHEET.x + SHEET.w / 2, 318, 24, DIM, Align::Center);

    const float x = SHEET.x + (SHEET.w - SCALE) / 2, y = SHEET.y + (SHEET.h - SCALE) / 2;
    if (learned_) painter.ink(whole_, x, y, SCALE, PEN, DIM);  // what was still to come
    painter.ink(shown_, x, y, SCALE, PEN, TEXT);

    for (int d = 0; d < DIGITS; ++d) {
        const bool free = !learned_ && duel_->phase() == Phase::Drawing && duel_->yourGuess() < 0;
        const bool solution = learned_ && d == duel_->secret();
        numbers_[d].draw(painter, app_.mouse, solution, free || solution);
    }
    drawSide(painter);
}
