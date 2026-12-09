#pragma once

#include "Palette.hpp"

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

#include <string>
#include <unordered_map>
#include <vector>

namespace ui {

// Rendu de texte avec cache de textures SDL2 pour de hautes performances.
class TextRenderer {
public:
    TextRenderer(SDL_Renderer* renderer, TTF_Font* fontSmall, TTF_Font* fontRegular, TTF_Font* fontTitle);
    ~TextRenderer();

    TextRenderer(const TextRenderer&) = delete;
    TextRenderer& operator=(const TextRenderer&) = delete;

    enum class Size { Small, Regular, Title };

    void drawText(const std::string& text, int x, int y, Color color, Size size = Size::Small) const;
    void drawCenteredText(const std::string& text, const SDL_Rect& rect, Color color, Size size = Size::Small) const;
    void clearCache();

private:
    struct CachedGlyph {
        SDL_Texture* texture = nullptr;
        int w = 0;
        int h = 0;
    };

    const CachedGlyph* acquire(const std::string& text, Color color, Size size) const;

    SDL_Renderer* renderer_;
    TTF_Font* fontSmall_;
    TTF_Font* fontRegular_;
    TTF_Font* fontTitle_;
    mutable std::unordered_map<std::string, CachedGlyph> cache_;
};

struct ButtonWidget {
    SDL_Rect rect{0, 0, 0, 0};
    std::string label;
    bool active = false;
    bool hovered = false;
    float radius = 6.0f;

    bool contains(int x, int y) const noexcept {
        return x >= rect.x && x < rect.x + rect.w && y >= rect.y && y < rect.y + rect.h;
    }

    void updateHover(int mouseX, int mouseY) noexcept { hovered = contains(mouseX, mouseY); }
    void draw(SDL_Renderer* renderer, const TextRenderer& text) const;
};

struct StepperWidget {
    ButtonWidget minusBtn;
    SDL_Rect valueRect{0, 0, 0, 0};
    ButtonWidget plusBtn;
    int labelX = 0;
    std::string label;
    std::string valueText;

    void layout(int x, int y, int width, int height, const std::string& lbl, const std::string& val);
    void updateHover(int mouseX, int mouseY) noexcept;
    void draw(SDL_Renderer* renderer, const TextRenderer& text) const;
};

struct ToggleGroupWidget {
    std::vector<ButtonWidget> buttons;

    void updateHover(int mouseX, int mouseY) noexcept;
    void draw(SDL_Renderer* renderer, const TextRenderer& text) const;
};

void setDrawColor(SDL_Renderer* renderer, Color c);
void fillRect(SDL_Renderer* renderer, const SDL_Rect& rect, Color c);
void drawRect(SDL_Renderer* renderer, const SDL_Rect& rect, Color c);
void fillRoundedRect(SDL_Renderer* renderer, const SDL_Rect& rect, float radius, Color c);
void drawRoundedBorder(SDL_Renderer* renderer, const SDL_Rect& rect, float radius, Color c);

} // namespace ui
