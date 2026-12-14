#pragma once

#include "app.h"
#include "widgets.h"

// Draw anything and watch the model think
class PracticeScreen : public Screen {
public:
    explicit PracticeScreen(App& app);

    void press(float x, float y) override;
    void move(float x, float y) override { paper_.move(x, y); }
    void release() override { paper_.release(); }
    void key(SDL_Keycode key) override;
    void update(float seconds) override;
    void draw(Painter& painter) override;

private:
    Paper paper_;
    Button clear_, undo_;
    Reading reading_;
    Image influence_{};
    int explained_ = -1;  // the digit the colours are about
    int asked_ = -1;      // picked by the user, -1 = always the best guess
    int seenVersion_ = 0;
    bool explanationOld_ = false;
    float sinceExplained_ = 1.0f;

    void ask(int digit);
};
