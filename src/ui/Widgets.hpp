#pragma once

#include "Palette.hpp"

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

#include <string>
#include <vector>

namespace ui {

class TextRenderer {
public:
    TextRenderer(SDL_Renderer* renderer, TTF_Font* fontSmall, TTF_Font* fontRegular);

    void drawText(const std::string& text, int x, int y, Color color, bool small = false) const;
    void drawCenteredText(const std::string& text, const SDL_Rect& rect, Color color, bool small = false) const;

private:
    SDL_Renderer* renderer_;
    TTF_Font* fontSmall_;
    TTF_Font* fontRegular_;
};

struct ButtonWidget {
    SDL_Rect rect{0, 0, 0, 0};
    std::string label;
    bool active = false;

    bool contains(int x, int y) const noexcept {
        return x >= rect.x && x < rect.x + rect.w && y >= rect.y && y < rect.y + rect.h;
    }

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
    void draw(SDL_Renderer* renderer, const TextRenderer& text) const;
};

struct ToggleGroupWidget {
    std::vector<ButtonWidget> buttons;

    void draw(SDL_Renderer* renderer, const TextRenderer& text) const;
};

void setDrawColor(SDL_Renderer* renderer, Color c);
void fillRect(SDL_Renderer* renderer, const SDL_Rect& rect, Color c);
void drawRect(SDL_Renderer* renderer, const SDL_Rect& rect, Color c);

} // namespace ui
