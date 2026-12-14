#pragma once

#include "agent/studio.h"
#include "agent/tactics.h"
#include "model/mistakes.h"
#include "model/reader.h"
#include "painter.h"

#include <memory>
#include <random>

class App;

// One page of the app. Positions are in view coordinates.
class Screen {
public:
    explicit Screen(App& app) : app_(app) {}
    virtual ~Screen() = default;

    virtual void press(float, float) {}
    virtual void move(float, float) {}
    virtual void release() {}
    virtual void key(SDL_Keycode) {}
    virtual void update(float) {}
    virtual void draw(Painter& painter) = 0;

protected:
    App& app_;
};

// Owns the window, the model and the screen on show
class App {
public:
    App();
    ~App();

    bool init();
    void run();

    // For one turn of the main loop; tests call these directly
    void handle(const SDL_Event& event);
    void frame(float seconds);

    template <class Page, class... Args>
    void open(Args&&... args) {
        next_ = std::make_unique<Page>(*this, std::forward<Args>(args)...);
    }
    void openMenu();
    void quit() { running_ = false; }

    Reader reader;
    Mistakes mistakes;
    std::unique_ptr<Studio> studio;  // the agent that learns to draw
    TacticLearner tactics;           // and what it learns in duels
    std::string tacticsPath;
    std::mt19937 rng;
    Point mouse{-1.0f, -1.0f};

private:
    SDL_Window* window_ = nullptr;
    std::unique_ptr<Painter> painter_;
    std::unique_ptr<Screen> screen_, next_;
    bool running_ = true;

    bool loadAssets();
};
