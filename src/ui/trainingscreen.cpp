#include "trainingscreen.h"

#include <cmath>
#include <cstdio>

namespace {
constexpr float CELL = 92, GAP = 8, LEFT = 24, TOP = 84;
constexpr float RIGHT = 548;
constexpr Rect CURVE{LEFT, 352, 492, 130};
constexpr Rect BIG{RIGHT, TOP, 236, 236};
constexpr float ATTEMPT = 64;
constexpr Rect ATTEMPTS{RIGHT, 456, 6 * ATTEMPT + 5 * 8, ATTEMPT};
constexpr float NOTE_TIME = 5.0f;
constexpr float CONFIRM_TIME = 3.0f;

Rect cell(int digit) { return {LEFT + digit % 5 * (CELL + GAP), TOP + digit / 5 * (CELL + 26), CELL, CELL}; }
Rect attemptBox(int i) { return {ATTEMPTS.x + i * (ATTEMPT + 8), ATTEMPTS.y, ATTEMPT, ATTEMPT}; }

// Space around a drawing inside its box
Rect inner(Rect box) {
    const float edge = box.w * 0.16f;
    return {box.x + edge, box.y + edge, box.w - 2 * edge, box.h - 2 * edge};
}

void drawInto(Painter& painter, const Drawing& drawing, Rect box, float pen, Color color) {
    const Rect r = inner(box);
    painter.ink(drawing, r.x, r.y, r.w, pen, color);
}

std::string points(float value) {
    char text[16];
    if (std::abs(value) < 0.05f) return "0.0";
    std::snprintf(text, sizeof text, "%+.1f", value);
    return text;
}

std::string grouped(long number) {
    std::string text = std::to_string(number);
    for (int i = static_cast<int>(text.size()) - 3; i > 0; i -= 3) text.insert(i, ",");
    return text;
}
}  // namespace

TrainingScreen::TrainingScreen(App& app)
    : Screen(app),
      run_{{LEFT, 620, 240, 46}, "", "Space"},
      reset_{{276, 620, 240, 46}, "Forget everything", "R"},
      yes_{{RIGHT, 366, 208, 42}, "Yes", "Y"},
      no_{{RIGHT + 220, 366, 208, 42}, "No, try again", "N"},
      info_{{266, 20, 84, 34}, "Info", "I"} {
    const char* const names[] = {"Nothing", "A little", "A lot"};
    for (int i = 0; i < 3; ++i) ink_[i] = {{LEFT + i * 166.0f, 540, 160, 42}, names[i], ""};
    update(0.0f);
}

void TrainingScreen::choose(int digit) {
    chosen_ = digit;
    attempts_ = artists_[digit].attempts();
}

void TrainingScreen::say(const std::string& note) {
    note_ = note;
    noteAge_ = 0.0f;
}

void TrainingScreen::toggle() { app_.studio->setRunning(!app_.studio->running()); }

void TrainingScreen::judge(bool readable) {
    if (artists_[chosen_].rounds() == 0) return;
    if (readable) {
        app_.studio->likeCurrent(chosen_);
        say("Good, it will stay close to this " + std::to_string(chosen_));
        return;
    }
    app_.studio->reject(chosen_);
    app_.studio->setRunning(true);
    say("It starts again and avoids this shape");
}

void TrainingScreen::pick(int attempt) {
    if (attempt >= static_cast<int>(attempts_.size())) return;
    app_.studio->like(chosen_, attempts_[attempt]);
    say("It goes on from this attempt");
}

void TrainingScreen::press(float x, float y) {
    if (explaining_ || info_.hit(x, y)) {  // any click closes the explanation
        explaining_ = !explaining_;
        return;
    }
    if (backButton().hit(x, y)) app_.openMenu();
    for (int d = 0; d < DIGITS; ++d)
        if (cell(d).contains(x, y)) choose(d);
    if (run_.hit(x, y)) toggle();
    if (reset_.hit(x, y)) key(SDLK_r);
    if (yes_.hit(x, y)) judge(true);
    if (no_.hit(x, y)) judge(false);
    for (int i = 0; i < 3; ++i)
        if (ink_[i].hit(x, y)) app_.studio->setInk(i);
    for (int i = 0; i < Artist::SHOWN; ++i)
        if (attemptBox(i).contains(x, y)) pick(i);
}

void TrainingScreen::key(SDL_Keycode key) {
    if (explaining_ || key == SDLK_i) {
        explaining_ = !explaining_;
        return;
    }
    if (key == SDLK_ESCAPE) app_.openMenu();
    if (const int digit = digitKey(key); digit >= 0) choose(digit);
    if (key == SDLK_LEFT) choose((chosen_ + DIGITS - 1) % DIGITS);
    if (key == SDLK_RIGHT) choose((chosen_ + 1) % DIGITS);
    if (key == SDLK_SPACE) toggle();
    if (key == SDLK_y) judge(true);
    if (key == SDLK_n) judge(false);
    if (key == SDLK_r) {
        if (sinceReset_ < CONFIRM_TIME) {
            app_.studio->startOver();
            say("Back to random scribbles");
            sinceReset_ = CONFIRM_TIME;
        } else {
            sinceReset_ = 0.0f;
        }
    }
}

void TrainingScreen::update(float seconds) {
    noteAge_ += seconds;
    sinceReset_ += seconds;
    const long version = app_.studio->version();
    if (version == seen_) return;
    seen_ = version;
    artists_.clear();
    for (int d = 0; d < DIGITS; ++d) artists_.push_back(app_.studio->artist(d));
    // The attempts hold still under the mouse, or nobody could click the right one
    if (attempts_.empty() || !ATTEMPTS.contains(app_.mouse.x, app_.mouse.y)) attempts_ = artists_[chosen_].attempts();
}

void TrainingScreen::drawDigits(Painter& painter) {
    for (int d = 0; d < DIGITS; ++d) {
        const Rect box = cell(d);
        const bool chosen = d == chosen_, hover = box.contains(app_.mouse.x, app_.mouse.y);
        painter.frame(box, hover ? mix(PAPER, TEXT, 0.07f) : PAPER, chosen ? ACCENT : LINE, 10.0f, chosen ? 2.5f : 1.5f);
        const Artist& a = artists_[d];
        drawInto(painter, a.current().drawing, box, 2.4f, a.rounds() > 0 ? TEXT : DIM);
        const std::string sure = a.rounds() > 0 ? "  " + percent(a.history().back()) : "";
        painter.text(std::to_string(d) + sure, box.x + CELL / 2, box.y + CELL + 3, 14, chosen ? ACCENT : GRAY, Align::Center);
    }
}

void TrainingScreen::drawCurve(Painter& painter) {
    const std::vector<float>& history = artists_[chosen_].history();
    painter.text("How sure the model was of the attempts at " + aDigit(chosen_), CURVE.x, CURVE.y - 26, 15, GRAY);
    painter.frame(CURVE, PAPER, LINE, 8.0f);
    constexpr float STEP = 2.0f, EDGE = 6.0f;
    const float w = CURVE.w - 2 * EDGE, h = CURVE.h - 2 * EDGE;
    const int columns = static_cast<int>(w / STEP), rounds = static_cast<int>(history.size());
    if (rounds == 0) {
        painter.text("No attempts yet", CURVE.x + CURVE.w / 2, CURVE.y + 54, 16, DIM, Align::Center);
        return;
    }
    const int shown = std::max(rounds, 60);  // the first rounds already cover part of the width
    for (int c = 0; c < columns; ++c) {
        const int round = c * shown / columns;
        if (round >= rounds) break;
        const float height = std::max(history[round] * h, 1.0f);
        const float x = CURVE.x + EDGE + c * STEP, y = CURVE.y + EDGE + h - height;
        painter.fill({x, y, STEP, height}, mix(PAPER, ACCENT, 0.25f));
        painter.fill({x, y, STEP, 2.0f}, ACCENT);
    }
}

void TrainingScreen::drawChosen(Painter& painter) {
    const Artist& a = artists_[chosen_];
    const bool started = a.rounds() > 0;
    painter.frame(BIG, PAPER, LINE, 14.0f, 2.0f);
    drawInto(painter, a.current().drawing, BIG, 5.5f, started ? TEXT : DIM);

    const float x = BIG.x + BIG.w + 20, right = VIEW_W - 24;
    painter.text("Its points", x, TOP - 2, 19, TEXT, Align::Left, true);
    const Artist::Reward& reward = a.current().reward;
    const std::pair<const char*, float> rows[] = {{"Model reads it", reward.read}, {"Ink", reward.ink}, {"Your opinion", reward.taste}};
    float y = TOP + 34;
    for (const auto& [name, value] : rows) {
        painter.text(name, x, y, 15, GRAY);
        painter.text(started ? points(value) : "–", right, y, 15, !started ? DIM : value < -0.05f ? AGAINST : value > 0.05f ? FOR : GRAY,
                     Align::Right);
        y += 28;
    }
    painter.fill({x, y, right - x, 1.5f}, LINE);
    painter.text("Together", x, y + 9, 16, TEXT, Align::Left, true);
    painter.text(started ? points(reward.total()) : "–", right, y + 9, 16, TEXT, Align::Right, true);
    painter.text(std::to_string(a.rounds()) + (a.rounds() == 1 ? " round" : " rounds"), x, y + 54, 14, GRAY);
    painter.text(std::to_string(a.likes()) + " liked, " + std::to_string(a.rejections()) + " rejected", x, y + 76, 14, GRAY);

    painter.text("Can you read it as " + aDigit(chosen_) + "?", RIGHT, 334, 17, TEXT, Align::Left, true);
    yes_.draw(painter, app_.mouse, false, started);
    no_.draw(painter, app_.mouse, false, started);
}

void TrainingScreen::drawAttempts(Painter& painter) {
    painter.text("Or click the attempt you like best", RIGHT, 426, 15, GRAY);
    for (int i = 0; i < Artist::SHOWN; ++i) {
        const Rect box = attemptBox(i);
        const bool there = i < static_cast<int>(attempts_.size());
        const bool hover = there && box.contains(app_.mouse.x, app_.mouse.y);
        painter.frame(box, PAPER, hover ? ACCENT : LINE, 8.0f);
        if (!there) continue;
        drawInto(painter, attempts_[i].drawing, box, 1.8f, hover ? ACCENT : TEXT);
        painter.text(points(attempts_[i].reward.total()), box.x + ATTEMPT / 2, box.y + ATTEMPT + 3, 13, DIM, Align::Center);
    }
}

void TrainingScreen::drawInfo(Painter& painter) {
    painter.fill({-VIEW_W, -VIEW_H, 3 * VIEW_W, 3 * VIEW_H}, fade(BACKGROUND, 0.8f));
    const Rect box{170, 84, 660, 546};
    painter.frame(box, PANEL, LINE, 14.0f);
    const float x = box.x + 32;
    painter.text("What happens here?", x, box.y + 24, 24, TEXT, Align::Left, true);

    const std::pair<const char*, std::array<const char*, 2>> parts[] = {
        {"The goal", {"The agent learns to draw all ten digits, starting from random scribbles.",
                      "Nobody shows it a digit. It only gets points for what it tries."}},
        {"How it learns", {"Each round it makes 64 attempts per digit, all a little different.",
                           "The best ones decide what the next round looks like."}},
        {"Its points", {"It gets more the surer the model is that it sees the right digit.",
                        "Ink costs points, so the drawings become simpler. You set the price."}},
        {"Your part", {"The model is easily fooled. Say \"No\" to drawings you can't read,",
                       "and the agent looks for another shape. Say \"Yes\" to good ones."}},
        {"Afterwards", {"In a duel, the agent draws the digits the way it learned them here.",
                        "What it has learned is kept when you close the game."}},
    };
    float y = box.y + 74;
    for (const auto& [title, lines] : parts) {
        painter.text(title, x, y, 16, ACCENT, Align::Left, true);
        for (int i = 0; i < 2; ++i) painter.text(lines[i], x, y + 24 + i * 21.0f, 15, TEXT);
        y += 84;
    }
    painter.text("Click or press any key to close", box.x + box.w / 2, box.y + box.h - 32, 14, DIM, Align::Center);
}

void TrainingScreen::draw(Painter& painter) {
    const bool running = app_.studio->running();
    drawHeader(painter, app_.mouse, "Training", grouped(app_.studio->attempts()) + " attempts so far");
    info_.draw(painter, app_.mouse);
    drawDigits(painter);
    drawCurve(painter);
    drawChosen(painter);
    drawAttempts(painter);

    painter.text("What does ink cost?", LEFT, 508, 15, GRAY);
    for (int i = 0; i < 3; ++i) {
        ink_[i].draw(painter, app_.mouse);
        if (i == app_.studio->ink()) painter.fill({ink_[i].rect.x + 14, ink_[i].rect.y + 37, ink_[i].rect.w - 28, 3}, ACCENT, 1.5f);
    }
    run_.label = running ? "Pause" : app_.studio->attempts() > 0 ? "Go on learning" : "Start learning";
    run_.draw(painter, app_.mouse, !running);
    reset_.label = sinceReset_ < CONFIRM_TIME ? "Really? Click again" : "Forget everything";
    reset_.draw(painter, app_.mouse);

    const Rect box{RIGHT, 560, VIEW_W - 24 - RIGHT, 106};
    painter.frame(box, PANEL, PANEL, 12.0f);
    if (noteAge_ < NOTE_TIME) {
        painter.text(note_, box.x + 18, box.y + 41, 17, ACCENT);
    } else {
        const char* const lines[] = {"Nobody shows the agent a digit. It makes 64 attempts",
                                     "per round and moves towards those with most points.",
                                     "The model is easily fooled, so your opinion matters!"};
        for (int i = 0; i < 3; ++i) painter.text(lines[i], box.x + 18, box.y + 15 + i * 26.0f, 14, i == 2 ? TEXT : GRAY);
    }
    if (explaining_) drawInfo(painter);
}
