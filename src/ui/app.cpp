#include "app.h"

#include "menu.h"

#include <string>

namespace {
constexpr float LONGEST_FRAME = 0.1f;  // after the window was dragged or the computer slept
}

App::App() : rng(std::random_device{}()) {}

App::~App() {
    next_.reset();
    screen_.reset();
    painter_.reset();
    if (window_) SDL_DestroyWindow(window_);
    if (TTF_WasInit()) TTF_Quit();
    SDL_Quit();
}

bool App::loadAssets() {
    std::vector<std::string> folders = {DIGITDUEL_ASSETS "/"};
    if (char* base = SDL_GetBasePath()) {  // next to the program, for copies without the source code
        folders.insert(folders.begin(), std::string(base) + "assets/");
        SDL_free(base);
    }
    for (const std::string& folder : folders)
        if (reader.load(folder + "model.bin") && mistakes.load(folder + "mistakes.bin")) return true;
    SDL_Log("The trained model is missing or damaged (assets/model.bin, assets/mistakes.bin)");
    return false;
}

bool App::init() {
    if (SDL_Init(SDL_INIT_VIDEO) != 0 || TTF_Init() != 0) {
        SDL_Log("SDL doesn't start: %s", SDL_GetError());
        return false;
    }
    if (!loadAssets()) return false;
    window_ = SDL_CreateWindow("DigitDuel", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, static_cast<int>(VIEW_W),
                               static_cast<int>(VIEW_H), SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!window_) {
        SDL_Log("CreateWindow failed: %s", SDL_GetError());
        return false;
    }
    SDL_SetWindowMinimumSize(window_, static_cast<int>(VIEW_W / 2), static_cast<int>(VIEW_H / 2));
    painter_ = std::make_unique<Painter>();
    if (!painter_->init(window_)) return false;

    std::string folder;
    if (char* path = SDL_GetPrefPath("digitduel", "digitduel")) {
        folder = path;
        SDL_free(path);
    }
    studio = std::make_unique<Studio>(reader, folder + "agent.bin", rng());
    tacticsPath = folder + "tactics.txt";
    tactics.load(tacticsPath);
    openMenu();
    return true;
}

void App::openMenu() { open<Menu>(); }

void App::handle(const SDL_Event& event) {
    if (event.type == SDL_QUIT) running_ = false;
    if (!screen_) return;
    switch (event.type) {
        case SDL_MOUSEBUTTONDOWN:
            if (event.button.button != SDL_BUTTON_LEFT) break;
            mouse = painter_->toView(event.button.x, event.button.y);
            SDL_CaptureMouse(SDL_TRUE);  // keeps drawing when the pen leaves the window
            screen_->press(mouse.x, mouse.y);
            break;
        case SDL_MOUSEMOTION:
            mouse = painter_->toView(event.motion.x, event.motion.y);
            screen_->move(mouse.x, mouse.y);
            break;
        case SDL_MOUSEBUTTONUP:
            if (event.button.button != SDL_BUTTON_LEFT) break;
            SDL_CaptureMouse(SDL_FALSE);
            screen_->release();
            break;
        case SDL_KEYDOWN:
            if (!event.key.repeat) screen_->key(event.key.keysym.sym);
            break;
        case SDL_WINDOWEVENT:
            if (event.window.event == SDL_WINDOWEVENT_FOCUS_LOST) screen_->release();
            break;
        default:
            break;
    }
}

void App::frame(float seconds) {
    if (next_) screen_ = std::move(next_);
    screen_->update(std::min(seconds, LONGEST_FRAME));
    if (next_) screen_ = std::move(next_);
    painter_->begin();
    screen_->draw(*painter_);
    painter_->end();
}

void App::run() {
    Uint64 last = SDL_GetPerformanceCounter();
    while (running_) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            handle(event);
            if (next_) screen_ = std::move(next_);
        }
        const Uint64 now = SDL_GetPerformanceCounter();
        const float seconds = static_cast<float>(now - last) / SDL_GetPerformanceFrequency();
        last = now;
        frame(seconds);
        const Uint64 spent = (SDL_GetPerformanceCounter() - now) * 1000 / SDL_GetPerformanceFrequency();
        if (spent < 4) SDL_Delay(8);  // without vertical sync
    }
}
