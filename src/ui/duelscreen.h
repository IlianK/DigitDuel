#pragma once

#include "agent/pen.h"
#include "app.h"
#include "game/duel.h"
#include "widgets.h"

#include <optional>

// The agent draws; you and the model race to name the digit
class DuelScreen : public Screen {
public:
    explicit DuelScreen(App& app);

    void press(float x, float y) override;
    void key(SDL_Keycode key) override;
    void update(float seconds) override;
    void draw(Painter& painter) override;

private:
    std::optional<Duel> duel_;  // none until a level is picked
    std::array<Button, 3> levels_;
    std::array<Button, DIGITS> numbers_;
    Button next_, again_, reject_;
    Pen pen_;
    Drawing whole_, shown_;
    Tactic tactic_ = Tactic::Top;
    Reading reading_;
    float lifted_ = 0.0f;  // seconds since the pen last touched the paper
    bool learned_ = false, rejected_ = false;

    bool ready() const { return app_.studio->prepared() >= 1.0f; }
    void start(int level);
    void newDrawing();
    void advance();  // next round or next duel
    void reject();
    void learn();
    void drawLevels(Painter& painter);
    void drawTactics(Painter& painter, float x, float y, float width);
    void drawSide(Painter& painter);
    void drawResult(Painter& painter);
};
