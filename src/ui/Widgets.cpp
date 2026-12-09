#include "Widgets.hpp"

#include <vector>

namespace ui {

void setDrawColor(SDL_Renderer* renderer, Color c) {
    SDL_SetRenderDrawColor(renderer, c.r, c.g, c.b, c.a);
}

void fillRect(SDL_Renderer* renderer, const SDL_Rect& rect, Color c) {
    setDrawColor(renderer, c);
    SDL_RenderFillRect(renderer, &rect);
}

void drawRect(SDL_Renderer* renderer, const SDL_Rect& rect, Color c) {
    setDrawColor(renderer, c);
    SDL_RenderDrawRect(renderer, &rect);
}

TextRenderer::TextRenderer(SDL_Renderer* renderer, TTF_Font* fontSmall, TTF_Font* fontRegular)
    : renderer_(renderer), fontSmall_(fontSmall), fontRegular_(fontRegular) {}

void TextRenderer::drawText(const std::string& text, int x, int y, Color color, bool small) const {
    if (text.empty() || !renderer_) {
        return;
    }
    TTF_Font* font = small ? fontSmall_ : fontRegular_;
    if (!font) {
        return;
    }
    const SDL_Color sdlColor{color.r, color.g, color.b, color.a};
    SDL_Surface* surface = TTF_RenderUTF8_Blended(font, text.c_str(), sdlColor);
    if (!surface) {
        return;
    }
    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer_, surface);
    if (texture) {
        const SDL_Rect dst{x, y, surface->w, surface->h};
        SDL_RenderCopy(renderer_, texture, nullptr, &dst);
        SDL_DestroyTexture(texture);
    }
    SDL_FreeSurface(surface);
}

void TextRenderer::drawCenteredText(const std::string& text,
                                    const SDL_Rect& rect,
                                    Color color,
                                    bool small) const {
    if (text.empty() || !renderer_) {
        return;
    }
    TTF_Font* font = small ? fontSmall_ : fontRegular_;
    if (!font) {
        return;
    }
    int w = 0;
    int h = 0;
    if (TTF_SizeUTF8(font, text.c_str(), &w, &h) != 0) {
        return;
    }
    const int x = rect.x + (rect.w - w) / 2;
    const int y = rect.y + (rect.h - h) / 2;
    drawText(text, x, y, color, small);
}

void ButtonWidget::draw(SDL_Renderer* renderer, const TextRenderer& text) const {
    fillRect(renderer, rect, active ? Palette::kButtonActive : Palette::kButtonBg);
    drawRect(renderer, rect, Palette::kBorder);
    text.drawCenteredText(label, rect, Palette::kTextPrimary, true);
}

void StepperWidget::layout(int x,
                           int y,
                           int width,
                           int height,
                           const std::string& lbl,
                           const std::string& val) {
    labelX = x;
    label = lbl;
    valueText = val;
    const int btnW = height;
    const int labelW = width / 2;
    const int ctrlX = x + labelW;
    const int ctrlW = width - labelW;
    minusBtn = {SDL_Rect{ctrlX, y, btnW, height}, "-", false};
    valueRect = SDL_Rect{ctrlX + btnW + 2, y, ctrlW - 2 * btnW - 4, height};
    plusBtn = {SDL_Rect{ctrlX + ctrlW - btnW, y, btnW, height}, "+", false};
}

void StepperWidget::draw(SDL_Renderer* renderer, const TextRenderer& text) const {
    text.drawText(label, labelX, minusBtn.rect.y + 4, Palette::kTextPrimary, true);
    minusBtn.draw(renderer, text);
    fillRect(renderer, valueRect, Palette::kCardBg);
    drawRect(renderer, valueRect, Palette::kBorder);
    text.drawCenteredText(valueText, valueRect, Palette::kTextPrimary, true);
    plusBtn.draw(renderer, text);
}

void ToggleGroupWidget::draw(SDL_Renderer* renderer, const TextRenderer& text) const {
    for (const auto& btn : buttons) {
        btn.draw(renderer, text);
    }
}

} // namespace ui
