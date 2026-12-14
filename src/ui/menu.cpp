#include "menu.h"

#include "duelscreen.h"
#include "mistakesscreen.h"
#include "model/handwriting.h"
#include "practicescreen.h"
#include "trainingscreen.h"

namespace {
constexpr float WRITING = 1.6f;  // seconds per digit
constexpr float REST = 1.4f;
constexpr Rect DEMO{560, 150, 380, 380};

const char* const EXPLANATIONS[] = {"See what the model sees", "Watch an agent learn to draw",
                                    "Read its drawings before the model does", "What the model gets wrong"};
}  // namespace

Menu::Menu(App& app) : Screen(app) {
    const char* const names[] = {"Practice", "Training", "Duel", "Mistakes"};
    for (int i = 0; i < 4; ++i)
        buttons_.push_back({{70, 250 + i * 84.0f, 360, 66}, names[i], std::to_string(i + 1)});
    nextDigit();
}

void Menu::choose(int index) {
    if (index == 0) app_.open<PracticeScreen>();
    if (index == 1) app_.open<TrainingScreen>();
    if (index == 2) app_.open<DuelScreen>();
    if (index == 3) app_.open<MistakesScreen>();
}

void Menu::press(float x, float y) {
    for (int i = 0; i < static_cast<int>(buttons_.size()); ++i)
        if (buttons_[i].hit(x, y)) choose(i);
}

void Menu::key(SDL_Keycode key) {
    if (key >= SDLK_1 && key <= SDLK_4) choose(key - SDLK_1);
    if (key >= SDLK_KP_1 && key <= SDLK_KP_4) choose(key - SDLK_KP_1);
    if (key == SDLK_ESCAPE) app_.quit();
}

void Menu::nextDigit() {
    const int shift = std::uniform_int_distribution<int>(1, DIGITS - 1)(app_.rng);
    digit_ = digit_ < 0 ? shift : (digit_ + shift) % DIGITS;
    const int variant = std::uniform_int_distribution<int>(0, variantCount(digit_) - 1)(app_.rng);
    whole_ = distort(writeDigit(digit_, variant, app_.rng), app_.rng);
    clock_ = 0.0f;
}

void Menu::update(float seconds) {
    clock_ += seconds;
    if (clock_ > WRITING + REST) nextDigit();
    if (clock_ <= WRITING + 2 * seconds) {
        shown_ = firstPart(whole_, std::min(clock_ / WRITING, 1.0f));
        reading_ = app_.reader.read(shown_, 1.5f, clock_ >= WRITING);
    }
}

void Menu::draw(Painter& painter) {
    painter.text("Digit", 70, 78, 62, TEXT, Align::Left, true);
    painter.text("Duel", 70 + painter.textWidth("Digit", 62, true), 78, 62, ACCENT, Align::Left, true);
    painter.text("A model reads digits. An agent learns to draw them.", 72, 166, 17, GRAY);

    for (int i = 0; i < static_cast<int>(buttons_.size()); ++i) {
        const Button& b = buttons_[i];
        const bool hover = b.hit(app_.mouse.x, app_.mouse.y);
        painter.frame(b.rect, hover ? mix(PANEL, TEXT, 0.12f) : PANEL, hover ? ACCENT : LINE, 12.0f);
        painter.text(b.label, b.rect.x + 22, b.rect.y + 10, 21, TEXT, Align::Left, true);
        painter.text(EXPLANATIONS[i], b.rect.x + 22, b.rect.y + 38, 14, GRAY);
        painter.text(b.shortcut, b.rect.x + b.rect.w - 22, b.rect.y + 22, 17, DIM, Align::Right);
    }

    painter.frame(DEMO, PAPER, LINE, 14.0f, 2.0f);
    constexpr float SCALE = 250.0f;
    painter.ink(shown_, DEMO.x + (DEMO.w - SCALE) / 2, DEMO.y + (DEMO.h - SCALE) / 2, SCALE, 9.0f, TEXT);
    const float middle = DEMO.x + DEMO.w / 2;
    if (reading_.empty) {
        painter.text("Thinking…", middle, DEMO.y + DEMO.h + 22, 20, DIM, Align::Center);
    } else {
        const bool sure = reading_.confidence() >= 0.9f;
        painter.text((sure ? "It's " : "Maybe ") + aDigit(reading_.digit()), middle, DEMO.y + DEMO.h + 18, 26,
                     sure ? ACCENT : TEXT, Align::Center, true);
        painter.text(percent(reading_.confidence()) + " sure", middle, DEMO.y + DEMO.h + 54, 16, GRAY, Align::Center);
    }
}
