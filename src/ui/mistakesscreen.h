#pragma once

#include "app.h"
#include "widgets.h"

// How often the model takes one digit for another, with the images it got wrong
class MistakesScreen : public Screen {
public:
    explicit MistakesScreen(App& app);

    void press(float x, float y) override;
    void key(SDL_Keycode key) override;
    void draw(Painter& painter) override;

private:
    int digit_ = 0, guess_ = 0;  // the cell on show

    void choose(int digit, int guess);
    void step(int dx, int dy);
};
