#include "practicescreen.h"

namespace {
constexpr Rect SCORES{580, 100, 190, 300};
constexpr Rect SMALL{800, 108, 168, 168};
constexpr float EXPLAIN_EVERY = 0.05f;  // seconds; explaining takes many passes of the network
}  // namespace

PracticeScreen::PracticeScreen(App& app)
    : Screen(app),
      paper_({24, 84, 520, 520}),
      clear_{{24, 620, 150, 42}, "Clear", "C"},
      undo_{{186, 620, 150, 42}, "Undo", "Z"} {}

void PracticeScreen::ask(int digit) {
    asked_ = asked_ == digit ? -1 : digit;
    explanationOld_ = true;
    sinceExplained_ = EXPLAIN_EVERY;
}

void PracticeScreen::press(float x, float y) {
    if (backButton().hit(x, y)) app_.openMenu();
    if (clear_.hit(x, y)) paper_.clear();
    if (undo_.hit(x, y)) paper_.undo();
    if (Rect{SCORES.x - 8, SCORES.y, SCORES.w + 16, SCORES.h}.contains(x, y))
        ask(std::clamp(static_cast<int>((y - SCORES.y) / SCORES.h * DIGITS), 0, DIGITS - 1));
    paper_.press(x, y);
}

void PracticeScreen::key(SDL_Keycode key) {
    if (key == SDLK_ESCAPE) app_.openMenu();
    if (key == SDLK_c || key == SDLK_BACKSPACE || key == SDLK_DELETE) paper_.clear();
    if (key == SDLK_z) paper_.undo();
    if (const int digit = digitKey(key); digit >= 0) ask(digit);
}

void PracticeScreen::update(float seconds) {
    sinceExplained_ += seconds;
    paper_.update(seconds);
    if (paper_.version() != seenVersion_) {
        seenVersion_ = paper_.version();
        reading_ = app_.reader.read(paper_.drawing(), paper_.side(), paper_.finished());
        explanationOld_ = true;
    }
    if (reading_.empty) {
        explained_ = -1;
    } else if (explanationOld_ && sinceExplained_ >= EXPLAIN_EVERY) {
        explained_ = asked_ >= 0 ? asked_ : reading_.digit();
        influence_ = app_.reader.influence(reading_, explained_);
        explanationOld_ = false;
        sinceExplained_ = 0.0f;
    }
}

void PracticeScreen::draw(Painter& painter) {
    drawHeader(painter, app_.mouse, "Practice", "Draw one digit");
    paper_.draw(painter);
    if (paper_.isEmpty())
        painter.text("Draw here", paper_.rect.x + paper_.rect.w / 2, paper_.rect.y + 244, 22, DIM, Align::Center);
    paper_.drawInk(painter, [this](Point p) {
        if (explained_ < 0) return TEXT;
        // The same place in the small image decides the colour
        const int x = static_cast<int>(p.x * reading_.placement.scale + reading_.placement.dx);
        const int y = static_cast<int>(p.y * reading_.placement.scale + reading_.placement.dy);
        if (x < 0 || y < 0 || x >= SIDE || y >= SIDE) return TEXT;
        return influenceColor(influence_[y * SIDE + x]);
    });
    clear_.draw(painter, app_.mouse, false, !paper_.isEmpty());
    undo_.draw(painter, app_.mouse, false, !paper_.isEmpty());

    painter.text("How likely is each digit?", SCORES.x, 74, 15, GRAY);
    drawScores(painter, reading_.scores, SCORES, explained_);
    painter.text("What the model sees", SMALL.x, 74, 15, GRAY);
    painter.frame({SMALL.x - 2, SMALL.y - 2, SMALL.w + 4, SMALL.h + 4}, PAPER, LINE, 3.0f);
    painter.pixels(reading_.seen, SMALL, explained_ >= 0 ? &influence_ : nullptr);
    painter.text("28 × 28 pixels", SMALL.x, SMALL.y + SMALL.h + 8, 13, DIM);

    const float x = SCORES.x, y = 430;
    painter.frame({x - 8, y, 404, 174}, PANEL, PANEL, 12.0f);
    if (explained_ < 0) {
        painter.text("The model is waiting for a digit", x + 12, y + 18, 18, GRAY);
    } else {
        const float sure = reading_.confidence();
        const std::string digit = aDigit(reading_.digit());
        painter.text(sure >= 0.9f ? "That's " + digit : sure >= 0.5f ? "Maybe " + digit : "No idea yet", x + 12, y + 14, 22,
                     sure >= 0.9f ? ACCENT : TEXT, Align::Left, true);
        painter.dot(x + 20, y + 67, 6, FOR);
        painter.text("speaks for " + aDigit(explained_), x + 36, y + 56, 16, TEXT);
        painter.dot(x + 20, y + 93, 6, AGAINST);
        painter.text("speaks against " + aDigit(explained_), x + 36, y + 82, 16, TEXT);
    }
    painter.text("Click a bar or press 0–9 to ask about another digit", x + 12, y + 140, 14, DIM);
}
