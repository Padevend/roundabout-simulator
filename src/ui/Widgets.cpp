#include "Widgets.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace ui {

namespace {

constexpr float kHalfPi = 1.57079632679489661923f;
constexpr std::size_t kMaxCachedTexts = 512;

SDL_Color toSdlColor(Color c) {
    return SDL_Color{c.r, c.g, c.b, c.a};
}

void appendCornerArc(std::vector<SDL_FPoint>& pts,
                     float cx,
                     float cy,
                     float radius,
                     float startAngle,
                     int segments) {
    for (int i = 0; i <= segments; ++i) {
        const float a = startAngle + (kHalfPi * static_cast<float>(i)) / static_cast<float>(segments);
        pts.push_back(SDL_FPoint{cx + std::cos(a) * radius, cy + std::sin(a) * radius});
    }
}

std::vector<SDL_FPoint> buildRoundedPerimeter(const SDL_Rect& rect, float radius, int cornerSegs = 6) {
    const float r = std::clamp(radius, 0.0f, std::min(static_cast<float>(rect.w), static_cast<float>(rect.h)) * 0.5f);
    const float x0 = static_cast<float>(rect.x);
    const float y0 = static_cast<float>(rect.y);
    const float x1 = x0 + static_cast<float>(rect.w);
    const float y1 = y0 + static_cast<float>(rect.h);

    std::vector<SDL_FPoint> pts;
    if (r < 0.5f) {
        pts = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
        return pts;
    }
    pts.reserve(static_cast<std::size_t>((cornerSegs + 1) * 4));
    appendCornerArc(pts, x1 - r, y0 + r, r, -kHalfPi, cornerSegs);
    appendCornerArc(pts, x1 - r, y1 - r, r, 0.0f, cornerSegs);
    appendCornerArc(pts, x0 + r, y1 - r, r, kHalfPi, cornerSegs);
    appendCornerArc(pts, x0 + r, y0 + r, r, 2.0f * kHalfPi, cornerSegs);
    return pts;
}

} // namespace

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

void fillRoundedRect(SDL_Renderer* renderer, const SDL_Rect& rect, float radius, Color c) {
    if (rect.w <= 0 || rect.h <= 0) return;
    const auto perim = buildRoundedPerimeter(rect, radius);
    const SDL_Color sc = toSdlColor(c);
    const float cx = static_cast<float>(rect.x) + static_cast<float>(rect.w) * 0.5f;
    const float cy = static_cast<float>(rect.y) + static_cast<float>(rect.h) * 0.5f;

    std::vector<SDL_Vertex> verts;
    std::vector<int> indices;
    verts.reserve(perim.size() + 1);
    indices.reserve(perim.size() * 3);
    verts.push_back({SDL_FPoint{cx, cy}, sc, {0.0f, 0.0f}});
    for (const auto& p : perim) {
        verts.push_back({p, sc, {0.0f, 0.0f}});
    }
    const int n = static_cast<int>(perim.size());
    for (int i = 0; i < n; ++i) {
        indices.push_back(0);
        indices.push_back(i + 1);
        indices.push_back(((i + 1) % n) + 1);
    }
    SDL_RenderGeometry(renderer, nullptr, verts.data(), static_cast<int>(verts.size()),
                       indices.data(), static_cast<int>(indices.size()));
}

void drawRoundedBorder(SDL_Renderer* renderer, const SDL_Rect& rect, float radius, Color c) {
    if (rect.w <= 1 || rect.h <= 1) return;
    auto perim = buildRoundedPerimeter(rect, radius);
    perim.push_back(perim.front());
    setDrawColor(renderer, c);
    SDL_RenderDrawLinesF(renderer, perim.data(), static_cast<int>(perim.size()));
}

TextRenderer::TextRenderer(SDL_Renderer* renderer,
                           TTF_Font* fontSmall,
                           TTF_Font* fontRegular,
                           TTF_Font* fontTitle)
    : renderer_(renderer), fontSmall_(fontSmall), fontRegular_(fontRegular), fontTitle_(fontTitle) {}

TextRenderer::~TextRenderer() {
    clearCache();
}

void TextRenderer::clearCache() {
    for (auto& kv : cache_) {
        if (kv.second.texture) {
            SDL_DestroyTexture(kv.second.texture);
        }
    }
    cache_.clear();
}

const TextRenderer::CachedGlyph* TextRenderer::acquire(const std::string& text,
                                                       Color color,
                                                       Size size) const {
    if (text.empty() || !renderer_) return nullptr;
    TTF_Font* font = fontSmall_;
    if (size == Size::Regular) font = fontRegular_ ? fontRegular_ : fontSmall_;
    else if (size == Size::Title) font = fontTitle_ ? fontTitle_ : fontRegular_;
    if (!font) return nullptr;

    const std::string key = std::to_string(static_cast<int>(size)) + "|" +
                            std::to_string(color.r) + "," + std::to_string(color.g) + "," +
                            std::to_string(color.b) + "," + std::to_string(color.a) + "|" + text;
    if (const auto it = cache_.find(key); it != cache_.end()) {
        return &it->second;
    }
    if (cache_.size() >= kMaxCachedTexts) {
        for (auto& kv : cache_) {
            if (kv.second.texture) SDL_DestroyTexture(kv.second.texture);
        }
        cache_.clear();
    }

    SDL_Surface* surface = TTF_RenderUTF8_Blended(font, text.c_str(), toSdlColor(color));
    if (!surface) return nullptr;
    SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer_, surface);
    const int w = surface->w;
    const int h = surface->h;
    SDL_FreeSurface(surface);
    if (!tex) return nullptr;

    const auto [ins, ok] = cache_.emplace(key, CachedGlyph{tex, w, h});
    return ok ? &ins->second : nullptr;
}

void TextRenderer::drawText(const std::string& text, int x, int y, Color color, Size size) const {
    if (const auto* g = acquire(text, color, size)) {
        const SDL_Rect dst{x, y, g->w, g->h};
        SDL_RenderCopy(renderer_, g->texture, nullptr, &dst);
    }
}

void TextRenderer::drawCenteredText(const std::string& text,
                                    const SDL_Rect& rect,
                                    Color color,
                                    Size size) const {
    if (const auto* g = acquire(text, color, size)) {
        const SDL_Rect dst{rect.x + (rect.w - g->w) / 2, rect.y + (rect.h - g->h) / 2, g->w, g->h};
        SDL_RenderCopy(renderer_, g->texture, nullptr, &dst);
    }
}

void ButtonWidget::draw(SDL_Renderer* renderer, const TextRenderer& text) const {
    Color bg = Palette::kButtonBg;
    Color border = Palette::kCardBorder;
    if (active) {
        bg = Palette::kButtonActive;
        border = Palette::kButtonActiveBorder;
    } else if (hovered) {
        bg = Palette::kButtonHover;
        border = Palette::kGlassBorder;
    }

    fillRoundedRect(renderer, rect, radius, bg);
    drawRoundedBorder(renderer, rect, radius, border);
    text.drawCenteredText(label, rect, Palette::kTextPrimary, TextRenderer::Size::Small);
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
    const int ctrlW = std::min(126, width / 2);
    const int ctrlX = x + width - ctrlW;
    minusBtn = {SDL_Rect{ctrlX, y, btnW, height}, "-", false, false, 5.0f};
    valueRect = SDL_Rect{ctrlX + btnW + 3, y, ctrlW - 2 * btnW - 6, height};
    plusBtn = {SDL_Rect{ctrlX + ctrlW - btnW, y, btnW, height}, "+", false, false, 5.0f};
}

void StepperWidget::updateHover(int mouseX, int mouseY) noexcept {
    minusBtn.updateHover(mouseX, mouseY);
    plusBtn.updateHover(mouseX, mouseY);
}

void StepperWidget::draw(SDL_Renderer* renderer, const TextRenderer& text) const {
    text.drawText(label, labelX, minusBtn.rect.y + 4, Palette::kTextPrimary, TextRenderer::Size::Small);
    minusBtn.draw(renderer, text);
    fillRoundedRect(renderer, valueRect, 5.0f, Palette::kCardSubtle);
    drawRoundedBorder(renderer, valueRect, 5.0f, Palette::kCardBorder);
    text.drawCenteredText(valueText, valueRect, Palette::kTextPrimary, TextRenderer::Size::Small);
    plusBtn.draw(renderer, text);
}

void ToggleGroupWidget::updateHover(int mouseX, int mouseY) noexcept {
    for (auto& btn : buttons) {
        btn.updateHover(mouseX, mouseY);
    }
}

void ToggleGroupWidget::draw(SDL_Renderer* renderer, const TextRenderer& text) const {
    for (const auto& btn : buttons) {
        btn.draw(renderer, text);
    }
}

} // namespace ui
