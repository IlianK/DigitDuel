#pragma once

#include "app.h"
#include "widgets.h"

// The first screen. A pen writes random digits while the model reads along.
class Menu : public Screen {
public:
    explicit Menu(App& app);

    void press(float x, float y) override;
    void key(SDL_Keycode key) override;
    void update(float seconds) override;
    void draw(Painter& painter) override;

private:
    std::vector<Button> buttons_;
    int digit_ = -1;
    Drawing whole_, shown_;
    float clock_ = 0.0f;
    Reading reading_;

    void choose(int index);
    void nextDigit();
};
