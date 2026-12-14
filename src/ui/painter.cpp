#include "painter.h"

#include <cmath>
#include <fstream>
#include <limits>
#include <vector>

namespace {
constexpr int DISC = 128;
constexpr std::size_t MOST_LABELS = 600;

const std::vector<std::string> FONT_FOLDERS = {
    "/usr/share/fonts/truetype/dejavu/", "/usr/share/fonts/TTF/", "/usr/share/fonts/dejavu/",
    "/usr/share/fonts/dejavu-sans-fonts/", "/usr/local/share/fonts/dejavu/"};

std::string findFont(const std::string& name) {
    for (const std::string& folder : FONT_FOLDERS)
        if (std::ifstream(folder + name)) return folder + name;
    return {};
}
}  // namespace

Color mix(Color a, Color b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    auto between = [t](Uint8 x, Uint8 y) { return static_cast<Uint8>(std::lround(x + (y - x) * t)); };
    return {between(a.r, b.r), between(a.g, b.g), between(a.b, b.b), between(a.a, b.a)};
}

Color fade(Color c, float alpha) {
    c.a = static_cast<Uint8>(std::clamp(alpha, 0.0f, 1.0f) * c.a);
    return c;
}

Color influenceColor(float influence) {
    return mix(TEXT, influence > 0.0f ? FOR : AGAINST, std::sqrt(std::abs(influence)) * 1.2f);
}

Painter::~Painter() {
    forgetText();
    for (auto& entry : fonts_) TTF_CloseFont(entry.second);
    if (disc_) SDL_DestroyTexture(disc_);
    if (pixels_) SDL_DestroyTexture(pixels_);
    if (renderer_) SDL_DestroyRenderer(renderer_);
}

bool Painter::init(SDL_Window* window) {
    window_ = window;
    fontPaths_[0] = findFont("DejaVuSans.ttf");
    fontPaths_[1] = findFont("DejaVuSans-Bold.ttf");
    if (fontPaths_[0].empty() || fontPaths_[1].empty()) {
        SDL_Log("The DejaVu fonts are missing (package fonts-dejavu-core)");
        return false;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    renderer_ = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer_) renderer_ = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer_) {
        SDL_Log("CreateRenderer failed: %s", SDL_GetError());
        return false;
    }
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);

    // A white disc with a soft edge: draws dots, pen strokes and rounded corners
    std::vector<Uint32> disc(DISC * DISC);
    for (int y = 0; y < DISC; ++y)
        for (int x = 0; x < DISC; ++x) {
            const float inside = DISC / 2.0f - std::hypot(x + 0.5f - DISC / 2.0f, y + 0.5f - DISC / 2.0f);
            const Uint32 alpha = static_cast<Uint32>(std::clamp(inside / 2.0f, 0.0f, 1.0f) * 255.0f);
            disc[y * DISC + x] = alpha << 24 | 0xFFFFFF;
        }
    disc_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, DISC, DISC);
    pixels_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SIDE, SIDE);
    if (!disc_ || !pixels_) {
        SDL_Log("CreateTexture failed: %s", SDL_GetError());
        return false;
    }
    SDL_UpdateTexture(disc_, nullptr, disc.data(), DISC * sizeof(Uint32));
    SDL_SetTextureBlendMode(disc_, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(pixels_, SDL_ScaleModeNearest);
    return true;
}

void Painter::begin() {
    int w = 0, h = 0, windowW = 1, windowH = 1;
    SDL_GetRendererOutputSize(renderer_, &w, &h);
    SDL_GetWindowSize(window_, &windowW, &windowH);
    pixelsPerPoint_ = static_cast<float>(w) / std::max(windowW, 1);
    const float scale = std::max(0.1f, std::min(w / VIEW_W, h / VIEW_H));
    if (scale != scale_) {  // text is drawn again in the new size, so it stays sharp
        forgetText();
        for (auto& entry : fonts_) TTF_CloseFont(entry.second);
        fonts_.clear();
        scale_ = scale;
    }
    left_ = (w - VIEW_W * scale) / 2.0f;
    top_ = (h - VIEW_H * scale) / 2.0f;
    setColor(BACKGROUND);
    SDL_RenderClear(renderer_);
    if (labels_.size() > MOST_LABELS) forgetText();
}

Point Painter::toView(int x, int y) const {
    return {(x * pixelsPerPoint_ - left_) / scale_, (y * pixelsPerPoint_ - top_) / scale_};
}

SDL_FRect Painter::place(Rect r) const { return {left_ + r.x * scale_, top_ + r.y * scale_, r.w * scale_, r.h * scale_}; }

void Painter::setColor(Color c) { SDL_SetRenderDrawColor(renderer_, c.r, c.g, c.b, c.a); }

void Painter::fill(Rect rect, Color color, float radius) {
    radius = std::min({radius, rect.w / 2, rect.h / 2});
    setColor(color);
    if (radius <= 0.0f) {
        const SDL_FRect whole = place(rect);
        SDL_RenderFillRectF(renderer_, &whole);
        return;
    }
    // Whole pixels, so that no seams show between the parts
    const SDL_FRect f = place(rect);
    const int x0 = static_cast<int>(std::lround(f.x)), y0 = static_cast<int>(std::lround(f.y));
    const int x1 = static_cast<int>(std::lround(f.x + f.w)), y1 = static_cast<int>(std::lround(f.y + f.h));
    const int r = static_cast<int>(std::lround(radius * scale_));
    const SDL_Rect parts[3] = {{x0 + r, y0, x1 - x0 - 2 * r, y1 - y0},
                               {x0, y0 + r, r, y1 - y0 - 2 * r},
                               {x1 - r, y0 + r, r, y1 - y0 - 2 * r}};
    SDL_RenderFillRects(renderer_, parts, 3);
    SDL_SetTextureColorMod(disc_, color.r, color.g, color.b);
    SDL_SetTextureAlphaMod(disc_, color.a);
    constexpr int HALF = DISC / 2;
    for (int corner = 0; corner < 4; ++corner) {
        const int right = corner % 2, bottom = corner / 2;
        const SDL_Rect from{right * HALF, bottom * HALF, HALF, HALF};
        const SDL_Rect to{right ? x1 - r : x0, bottom ? y1 - r : y0, r, r};
        SDL_RenderCopy(renderer_, disc_, &from, &to);
    }
}

void Painter::frame(Rect rect, Color fillColor, Color border, float radius, float width) {
    fill(rect, border, radius);
    fill({rect.x + width, rect.y + width, rect.w - 2 * width, rect.h - 2 * width}, fillColor,
         std::max(radius - width, 0.0f));
}

void Painter::dot(float x, float y, float radius, Color color) {
    SDL_SetTextureColorMod(disc_, color.r, color.g, color.b);
    SDL_SetTextureAlphaMod(disc_, color.a);
    const SDL_FRect to = place({x - radius, y - radius, 2 * radius, 2 * radius});
    SDL_RenderCopyF(renderer_, disc_, nullptr, &to);
}

TTF_Font* Painter::font(float size, bool bold) {
    const int pixels = std::max(4, static_cast<int>(std::lround(size * scale_)));
    TTF_Font*& font = fonts_[{pixels, bold}];
    if (!font) font = TTF_OpenFont(fontPaths_[bold].c_str(), pixels);
    return font;
}

Painter::Label& Painter::label(const std::string& text, float size, Color c, bool bold) {
    const std::string key = std::to_string(std::lround(size * scale_)) + (bold ? "b" : "n") + std::to_string(c.r) +
                            "," + std::to_string(c.g) + "," + std::to_string(c.b) + ":" + text;
    Label& found = labels_[key];
    if (found.texture || text.empty()) return found;
    TTF_Font* f = font(size, bold);
    SDL_Surface* surface = f ? TTF_RenderUTF8_Blended(f, text.c_str(), {c.r, c.g, c.b, 255}) : nullptr;
    if (!surface) return found;
    found = {SDL_CreateTextureFromSurface(renderer_, surface), surface->w, surface->h};
    SDL_FreeSurface(surface);
    return found;
}

void Painter::text(const std::string& text, float x, float y, float size, Color color, Align align, bool bold) {
    Label& l = label(text, size, color, bold);
    if (!l.texture) return;
    SDL_SetTextureAlphaMod(l.texture, color.a);
    float px = left_ + x * scale_;
    if (align == Align::Center) px -= l.w / 2.0f;
    if (align == Align::Right) px -= static_cast<float>(l.w);
    const SDL_Rect to{static_cast<int>(std::lround(px)), static_cast<int>(std::lround(top_ + y * scale_)), l.w, l.h};
    SDL_RenderCopy(renderer_, l.texture, nullptr, &to);
}

float Painter::textWidth(const std::string& text, float size, bool bold) {
    int w = 0;
    if (TTF_Font* f = font(size, bold)) TTF_SizeUTF8(f, text.c_str(), &w, nullptr);
    return w / scale_;
}

void Painter::forgetText() {
    for (auto& entry : labels_)
        if (entry.second.texture) SDL_DestroyTexture(entry.second.texture);
    labels_.clear();
}

void Painter::ink(const Drawing& drawing, float x, float y, float scale, float radius,
                  const std::function<Color(Point)>& color) {
    const float spacing = std::max(radius * 0.3f, 0.5f) / std::max(scale, 1e-6f);
    for (const Stroke& stroke : drawing)
        for (std::size_t i = 0; i < stroke.size(); ++i) {
            const Point b = stroke[i], a = i > 0 ? stroke[i - 1] : b;
            const int steps = 1 + static_cast<int>(std::hypot(b.x - a.x, b.y - a.y) / spacing);
            for (int k = i > 0 ? 1 : steps; k <= steps; ++k) {
                const float t = static_cast<float>(k) / steps;
                const Point p{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
                dot(x + p.x * scale, y + p.y * scale, radius, color(p));
            }
        }
}

void Painter::ink(const Drawing& drawing, float x, float y, float scale, float radius, Color color) {
    ink(drawing, x, y, scale, radius, [color](Point) { return color; });
}

void Painter::pixels(const Image& image, Rect box, const Image* influence) {
    void* data = nullptr;
    int pitch = 0;
    if (SDL_LockTexture(pixels_, nullptr, &data, &pitch) != 0) return;
    for (int y = 0; y < SIDE; ++y) {
        Uint32* row = reinterpret_cast<Uint32*>(static_cast<Uint8*>(data) + y * pitch);
        for (int x = 0; x < SIDE; ++x) {
            const int k = y * SIDE + x;
            const Color full = influence ? influenceColor((*influence)[k]) : TEXT;
            const Color c = mix(PAPER, full, image[k]);
            row[x] = 0xFF000000u | Uint32(c.r) << 16 | Uint32(c.g) << 8 | c.b;
        }
    }
    SDL_UnlockTexture(pixels_);
    const SDL_FRect to = place(box);
    SDL_RenderCopyF(renderer_, pixels_, nullptr, &to);
}
