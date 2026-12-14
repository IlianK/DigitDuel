#pragma once

#include "app.h"
#include "widgets.h"

// Watch the agent learn to draw all ten digits, and tell it what people can read
class TrainingScreen : public Screen {
public:
    explicit TrainingScreen(App& app);
    ~TrainingScreen() override { app_.studio->setRunning(false); }

    void press(float x, float y) override;
    void key(SDL_Keycode key) override;
    void update(float seconds) override;
    void draw(Painter& painter) override;

private:
    std::vector<Artist> artists_;  // copies of what the studio has right now
    std::vector<Artist::Attempt> attempts_;
    Button run_, reset_, yes_, no_, info_;
    std::array<Button, 3> ink_;
    long seen_ = -1;
    int chosen_ = 5;
    float noteAge_ = 100.0f, sinceReset_ = 100.0f;
    std::string note_;
    bool explaining_ = false;

    void choose(int digit);
    void toggle();
    void judge(bool readable);
    void pick(int attempt);
    void say(const std::string& note);
    void drawDigits(Painter& painter);
    void drawCurve(Painter& painter);
    void drawChosen(Painter& painter);
    void drawAttempts(Painter& painter);
    void drawInfo(Painter& painter);
};
