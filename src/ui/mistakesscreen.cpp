#include "mistakesscreen.h"

#include <cmath>
#include <cstdio>

namespace {
constexpr float CELL = 46;
constexpr Rect TABLE{74, 146, CELL * DIGITS, CELL * DIGITS};
constexpr int COLUMNS = 4, ROWS = 4;
}  // namespace

MistakesScreen::MistakesScreen(App& app) : Screen(app) {
    int most = -1;
    for (int d = 0; d < DIGITS; ++d)
        for (int g = 0; g < DIGITS; ++g)
            if (d != g && app_.mistakes.counts[d][g] > most) {
                most = app_.mistakes.counts[d][g];
                choose(d, g);
            }
}

void MistakesScreen::choose(int digit, int guess) {
    digit_ = digit;
    guess_ = guess;
}

void MistakesScreen::step(int dx, int dy) {
    choose((digit_ + dy + DIGITS) % DIGITS, (guess_ + dx + DIGITS) % DIGITS);
}

void MistakesScreen::press(float x, float y) {
    if (backButton().hit(x, y)) app_.openMenu();
    if (TABLE.contains(x, y))
        choose(std::min(static_cast<int>((y - TABLE.y) / CELL), DIGITS - 1), std::min(static_cast<int>((x - TABLE.x) / CELL), DIGITS - 1));
}

void MistakesScreen::key(SDL_Keycode key) {
    if (key == SDLK_ESCAPE) app_.openMenu();
    if (key == SDLK_LEFT) step(-1, 0);
    if (key == SDLK_RIGHT) step(1, 0);
    if (key == SDLK_UP) step(0, -1);
    if (key == SDLK_DOWN) step(0, 1);
}

void MistakesScreen::draw(Painter& painter) {
    const Mistakes& m = app_.mistakes;
    char summary[96];
    std::snprintf(summary, sizeof summary, "%d of %d test digits wrong (%.1f%%)", m.wrong(), m.total(),
                  100.0 * m.wrong() / std::max(m.total(), 1));
    drawHeader(painter, app_.mouse, "Mistakes", summary);

    painter.text("The model read it as", TABLE.x + TABLE.w / 2, 84, 15, GRAY, Align::Center);
    painter.text("Digit", 24, 116, 15, GRAY);
    int most = 1;
    for (int d = 0; d < DIGITS; ++d)
        for (int g = 0; g < DIGITS; ++g)
            if (d != g) most = std::max(most, m.counts[d][g]);

    for (int d = 0; d < DIGITS; ++d) {
        painter.text(std::to_string(d), TABLE.x + (d + 0.5f) * CELL, 112, 19, d == guess_ ? TEXT : GRAY, Align::Center, true);
        painter.text(std::to_string(d), 50, TABLE.y + d * CELL + 11, 19, d == digit_ ? TEXT : GRAY, Align::Center, true);
        for (int g = 0; g < DIGITS; ++g) {
            const int count = m.counts[d][g];
            const Rect cell{TABLE.x + g * CELL + 1.5f, TABLE.y + d * CELL + 1.5f, CELL - 3, CELL - 3};
            const float share = std::sqrt(static_cast<float>(count) / most);
            const Color face = d == g ? mix(BACKGROUND, ACCENT, 0.22f) : count > 0 ? mix(PANEL, AGAINST, 0.15f + 0.75f * share) : PANEL;
            const bool chosen = d == digit_ && g == guess_;
            const bool hover = cell.contains(app_.mouse.x, app_.mouse.y);
            painter.frame(cell, face, chosen ? TEXT : hover ? GRAY : face, 6.0f, 2.0f);
            if (count > 0)
                painter.text(std::to_string(count), cell.x + cell.w / 2, cell.y + (d == g ? 13 : 11), d == g ? 12 : 16,
                             d != g && share > 0.55f ? BACKGROUND : TEXT, Align::Center, d != g);
        }
    }
    painter.text("Click a cell to see the images", TABLE.x, TABLE.y + TABLE.h + 12, 14, DIM);

    const float x = 580;
    if (digit_ == guess_) {
        painter.text(std::to_string(m.counts[digit_][digit_]) + " times right", x, 108, 22, ACCENT, Align::Left, true);
        painter.text("These are the " + std::to_string(digit_) + "s the model knew.", x, 144, 16, GRAY);
        painter.text("Only the wrong guesses are kept as images.", x, 168, 16, GRAY);
        return;
    }
    painter.text((digit_ == 8 ? "An " : "A ") + std::to_string(digit_) + " read as " + std::to_string(guess_), x, 84, 24, TEXT, Align::Left, true);
    const int count = m.counts[digit_][guess_];
    painter.text(count == 0 ? "This never happened" : count == 1 ? "This happened once" : "This happened " + std::to_string(count) + " times",
                 x, 116, 15, GRAY);
    int shown = 0;
    for (const Mistakes::Example& e : m.examples) {
        if (e.digit != digit_ || e.guess != guess_ || shown == COLUMNS * ROWS) continue;
        const Rect box{x + (shown % COLUMNS) * 100.0f, 150 + (shown / COLUMNS) * 122.0f, 88, 88};
        painter.pixels(e.image, box);
        painter.text(percent(e.confidence) + " sure", box.x + 44, box.y + 91, 13, GRAY, Align::Center);
        ++shown;
    }
    if (count > shown) painter.text("and " + std::to_string(count - shown) + " more", x, 640, 14, DIM);
}
