#pragma once

#include "model/ink.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

#include <functional>
#include <map>
#include <string>
#include <unordered_map>

// The size all screens are designed for; the picture is scaled to fit the window
constexpr float VIEW_W = 1000.0f;
constexpr float VIEW_H = 700.0f;

struct Color {
    Uint8 r = 0, g = 0, b = 0, a = 255;
};

constexpr Color BACKGROUND{18, 18, 24};
constexpr Color PANEL{30, 32, 42};
constexpr Color PAPER{25, 27, 35};
constexpr Color LINE{58, 62, 80};
constexpr Color TEXT{230, 232, 238};
constexpr Color GRAY{150, 154, 170};
constexpr Color DIM{100, 105, 125};
constexpr Color ACCENT{80, 227, 193};
constexpr Color FOR{96, 178, 255};       // speaks for the digit
constexpr Color AGAINST{255, 165, 70};   // speaks against it
constexpr Color DANGER{235, 90, 95};

Color mix(Color a, Color b, float t);
Color fade(Color c, float alpha);
// White without influence, blue if it speaks for the digit, orange if against
Color influenceColor(float influence);

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    bool contains(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};

enum class Align { Left, Center, Right };

class Painter {
public:
    ~Painter();

    bool init(SDL_Window* window);
    void begin();  // adapts to the window size and clears the picture
    void end() { SDL_RenderPresent(renderer_); }
    SDL_Renderer* renderer() const { return renderer_; }
    // From window coordinates to the coordinates of the screens
    Point toView(int x, int y) const;

    void fill(Rect rect, Color color, float radius = 0.0f);
    void frame(Rect rect, Color fill, Color border, float radius = 0.0f, float width = 1.5f);
    void dot(float x, float y, float radius, Color color);
    void text(const std::string& text, float x, float y, float size, Color color = TEXT,
              Align align = Align::Left, bool bold = false);
    float textWidth(const std::string& text, float size, bool bold = false);

    // Strokes, moved and scaled into place
    void ink(const Drawing& drawing, float x, float y, float scale, float radius,
             const std::function<Color(Point)>& color);
    void ink(const Drawing& drawing, float x, float y, float scale, float radius, Color color);
    // The small image as the network sees it, optionally coloured by influence
    void pixels(const Image& image, Rect box, const Image* influence = nullptr);

private:
    struct Label {
        SDL_Texture* texture = nullptr;
        int w = 0, h = 0;
    };

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* disc_ = nullptr;
    SDL_Texture* pixels_ = nullptr;
    std::string fontPaths_[2];
    std::map<std::pair<int, bool>, TTF_Font*> fonts_;
    std::unordered_map<std::string, Label> labels_;
    float scale_ = 1.0f, left_ = 0.0f, top_ = 0.0f;  // in pixels of the picture
    float pixelsPerPoint_ = 1.0f;                    // more than 1 on high-resolution screens

    SDL_FRect place(Rect rect) const;
    void setColor(Color color);
    TTF_Font* font(float size, bool bold);
    Label& label(const std::string& text, float size, Color color, bool bold);
    void forgetText();
};
