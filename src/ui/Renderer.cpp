#include "Renderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

namespace ui {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr int kTexSize = 256;

SDL_Color toSdl(Color c) {
    return SDL_Color{c.r, c.g, c.b, c.a};
}

std::uint32_t hash2d(int x, int y, int period) {
    const int wx = ((x % period) + period) % period;
    const int wy = ((y % period) + period) % period;
    std::uint32_t h = static_cast<std::uint32_t>(wx * 374761393 + wy * 668265263);
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

float smoothNoise(float x, float y, int period) {
    const int x0 = static_cast<int>(std::floor(x));
    const int y0 = static_cast<int>(std::floor(y));
    const float fx = x - static_cast<float>(x0);
    const float fy = y - static_cast<float>(y0);
    const float ux = fx * fx * (3.0f - 2.0f * fx);
    const float uy = fy * fy * (3.0f - 2.0f * fy);

    auto val = [&](int ix, int iy) {
        return static_cast<float>(hash2d(ix, iy, period) & 0xFFFFu) / 65535.0f;
    };
    const float v00 = val(x0, y0);
    const float v10 = val(x0 + 1, y0);
    const float v01 = val(x0, y0 + 1);
    const float v11 = val(x0 + 1, y0 + 1);
    const float ix0 = v00 + (v10 - v00) * ux;
    const float ix1 = v01 + (v11 - v01) * ux;
    return ix0 + (ix1 - ix0) * uy;
}

float periodicFbm(int px, int py) {
    const float x = static_cast<float>(px);
    const float y = static_cast<float>(py);
    const float n1 = smoothNoise(x / 32.0f, y / 32.0f, 8);
    const float n2 = smoothNoise(x / 16.0f, y / 16.0f, 16);
    const float n3 = smoothNoise(x / 8.0f, y / 8.0f, 32);
    const float n4 = smoothNoise(x / 2.0f, y / 2.0f, 128);
    return 0.45f * n1 + 0.28f * n2 + 0.17f * n3 + 0.10f * n4;
}

std::uint32_t packRgba(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) {
    return (static_cast<std::uint32_t>(r) << 24) |
           (static_cast<std::uint32_t>(g) << 16) |
           (static_cast<std::uint32_t>(b) << 8) |
           static_cast<std::uint32_t>(a);
}

SDL_Texture* createGrassTexture(SDL_Renderer* sdl) {
    std::vector<std::uint32_t> pixels(static_cast<std::size_t>(kTexSize * kTexSize));
    for (int y = 0; y < kTexSize; ++y) {
        for (int x = 0; x < kTexSize; ++x) {
            const float f = periodicFbm(x, y);
            const float fine = static_cast<float>(hash2d(x, y, kTexSize) & 0xFFu) / 255.0f;
            const float mix = std::clamp(f * 0.85f + fine * 0.15f, 0.0f, 1.0f);
            const auto r = static_cast<std::uint8_t>(52.0f + mix * 42.0f);
            const auto g = static_cast<std::uint8_t>(82.0f + mix * 48.0f);
            const auto b = static_cast<std::uint8_t>(30.0f + mix * 24.0f);
            pixels[static_cast<std::size_t>(y * kTexSize + x)] = packRgba(r, g, b, 255);
        }
    }
    SDL_Texture* tex = SDL_CreateTexture(sdl, SDL_PIXELFORMAT_RGBA8888,
                                         SDL_TEXTUREACCESS_STATIC, kTexSize, kTexSize);
    if (tex) {
        SDL_UpdateTexture(tex, nullptr, pixels.data(), kTexSize * 4);
    }
    return tex;
}

SDL_Texture* createGrainTexture(SDL_Renderer* sdl) {
    std::vector<std::uint32_t> pixels(static_cast<std::size_t>(kTexSize * kTexSize));
    for (int y = 0; y < kTexSize; ++y) {
        for (int x = 0; x < kTexSize; ++x) {
            const float macro = periodicFbm(x + 64, y + 32);
            const float micro = static_cast<float>(hash2d(x, y, kTexSize) & 0xFFu) / 255.0f;
            const bool lightSpeck = (micro > 0.55f);
            const std::uint8_t lum = lightSpeck ? 230 : 28;
            const auto alpha = static_cast<std::uint8_t>(std::clamp((macro * 18.0f + std::abs(micro - 0.5f) * 34.0f), 4.0f, 36.0f));
            pixels[static_cast<std::size_t>(y * kTexSize + x)] = packRgba(lum, lum, lum, alpha);
        }
    }
    SDL_Texture* tex = SDL_CreateTexture(sdl, SDL_PIXELFORMAT_RGBA8888,
                                         SDL_TEXTUREACCESS_STATIC, kTexSize, kTexSize);
    if (tex) {
        SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
        SDL_UpdateTexture(tex, nullptr, pixels.data(), kTexSize * 4);
    }
    return tex;
}

void tileTexture(SDL_Renderer* sdl, SDL_Texture* tex, int width, int height) {
    if (!tex) return;
    for (int y = 0; y < height; y += kTexSize) {
        for (int x = 0; x < width; x += kTexSize) {
            const SDL_Rect dst{x, y, kTexSize, kTexSize};
            SDL_RenderCopy(sdl, tex, nullptr, &dst);
        }
    }
}

void drawFilledCircle(SDL_Renderer* sdl, Vec2 center, float radius, Color color, int segments = 32) {
    if (radius <= 0.5f || segments < 3) return;
    std::vector<SDL_Vertex> verts;
    std::vector<int> indices;
    verts.reserve(static_cast<std::size_t>(segments + 1));
    indices.reserve(static_cast<std::size_t>(segments * 3));
    const SDL_Color sc = toSdl(color);
    verts.push_back({SDL_FPoint{center.x, center.y}, sc, {0.0f, 0.0f}});
    for (int i = 0; i < segments; ++i) {
        const float a = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(segments);
        verts.push_back({
            SDL_FPoint{center.x + std::cos(a) * radius, center.y + std::sin(a) * radius},
            sc, {0.0f, 0.0f}
        });
        indices.push_back(0);
        indices.push_back(i + 1);
        indices.push_back(((i + 1) % segments) + 1);
    }
    SDL_RenderGeometry(sdl, nullptr, verts.data(), static_cast<int>(verts.size()),
                       indices.data(), static_cast<int>(indices.size()));
}

void drawAnnulus(SDL_Renderer* sdl,
                 Vec2 center,
                 float innerR,
                 float outerR,
                 Color color,
                 int segments = 84) {
    std::vector<SDL_Vertex> verts;
    std::vector<int> indices;
    verts.reserve(static_cast<std::size_t>((segments + 1) * 2));
    indices.reserve(static_cast<std::size_t>(segments * 6));
    const SDL_Color sc = toSdl(color);
    for (int i = 0; i <= segments; ++i) {
        const float a = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(segments);
        const float cs = std::cos(a);
        const float sn = std::sin(a);
        verts.push_back({SDL_FPoint{center.x + cs * innerR, center.y + sn * innerR}, sc, {0.0f, 0.0f}});
        verts.push_back({SDL_FPoint{center.x + cs * outerR, center.y + sn * outerR}, sc, {0.0f, 0.0f}});
    }
    for (int i = 0; i < segments; ++i) {
        const int b = i * 2;
        indices.push_back(b);
        indices.push_back(b + 1);
        indices.push_back(b + 2);
        indices.push_back(b + 1);
        indices.push_back(b + 3);
        indices.push_back(b + 2);
    }
    SDL_RenderGeometry(sdl, nullptr, verts.data(), static_cast<int>(verts.size()),
                       indices.data(), static_cast<int>(indices.size()));
}

void drawTriangle(SDL_Renderer* sdl, Vec2 a, Vec2 b, Vec2 c, Color color) {
    const SDL_Color sc = toSdl(color);
    const SDL_Vertex verts[3] = {
        {SDL_FPoint{a.x, a.y}, sc, {0.0f, 0.0f}},
        {SDL_FPoint{b.x, b.y}, sc, {0.0f, 0.0f}},
        {SDL_FPoint{c.x, c.y}, sc, {0.0f, 0.0f}},
    };
    SDL_RenderGeometry(sdl, nullptr, verts, 3, nullptr, 0);
}

void drawOrientedBox(SDL_Renderer* sdl,
                     Vec2 center,
                     float angleRad,
                     float halfLen,
                     float halfWidth,
                     Color color) {
    const float cs = std::cos(angleRad);
    const float sn = std::sin(angleRad);
    const Vec2 f{cs * halfLen, sn * halfLen};
    const Vec2 r{-sn * halfWidth, cs * halfWidth};
    const SDL_Color sc = toSdl(color);
    const SDL_Vertex verts[4] = {
        {SDL_FPoint{center.x - f.x - r.x, center.y - f.y - r.y}, sc, {0.0f, 0.0f}},
        {SDL_FPoint{center.x + f.x - r.x, center.y + f.y - r.y}, sc, {0.0f, 0.0f}},
        {SDL_FPoint{center.x + f.x + r.x, center.y + f.y + r.y}, sc, {0.0f, 0.0f}},
        {SDL_FPoint{center.x - f.x + r.x, center.y - f.y + r.y}, sc, {0.0f, 0.0f}},
    };
    const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_RenderGeometry(sdl, nullptr, verts, 4, idx, 6);
}

void drawOrientedQuad(SDL_Renderer* sdl, Vec2 start, Vec2 end, float halfWidth, Color color) {
    const float dx = end.x - start.x;
    const float dy = end.y - start.y;
    const float len = std::hypot(dx, dy);
    if (len < 0.5f) return;
    const Vec2 mid{(start.x + end.x) * 0.5f, (start.y + end.y) * 0.5f};
    drawOrientedBox(sdl, mid, std::atan2(dy, dx), len * 0.5f, halfWidth, color);
}

void drawRoundedOrientedBox(SDL_Renderer* sdl,
                            Vec2 center,
                            float angleRad,
                            float halfLen,
                            float halfWidth,
                            float radius,
                            Color color) {
    const float r = std::clamp(radius, 0.0f, std::min(halfLen, halfWidth));
    if (r < 0.5f) {
        drawOrientedBox(sdl, center, angleRad, halfLen, halfWidth, color);
        return;
    }
    const float cs = std::cos(angleRad);
    const float sn = std::sin(angleRad);
    auto toWorld = [&](float lx, float ly) {
        return SDL_FPoint{center.x + lx * cs - ly * sn, center.y + lx * sn + ly * cs};
    };

    const SDL_Color sc = toSdl(color);
    std::vector<SDL_Vertex> verts;
    std::vector<int> indices;
    constexpr int kCornerSegs = 5;
    verts.push_back({SDL_FPoint{center.x, center.y}, sc, {0.0f, 0.0f}});

    struct Corner { float cx, cy, start; };
    const Corner corners[4] = {
        {halfLen - r, -halfWidth + r, -kPi * 0.5f},
        {halfLen - r, halfWidth - r, 0.0f},
        {-halfLen + r, halfWidth - r, kPi * 0.5f},
        {-halfLen + r, -halfWidth + r, kPi}
    };
    for (const auto& corner : corners) {
        for (int i = 0; i <= kCornerSegs; ++i) {
            const float a = corner.start + (kPi * 0.5f * static_cast<float>(i)) / static_cast<float>(kCornerSegs);
            verts.push_back({toWorld(corner.cx + std::cos(a) * r, corner.cy + std::sin(a) * r), sc, {0.0f, 0.0f}});
        }
    }
    const int n = static_cast<int>(verts.size()) - 1;
    for (int i = 0; i < n; ++i) {
        indices.push_back(0);
        indices.push_back(i + 1);
        indices.push_back(((i + 1) % n) + 1);
    }
    SDL_RenderGeometry(sdl, nullptr, verts.data(), static_cast<int>(verts.size()),
                       indices.data(), static_cast<int>(indices.size()));
}

void drawPedestrianFigure(SDL_Renderer* sdl, Vec2 center, float size, Color color, bool walking) {
    // Tête
    drawFilledCircle(sdl, Vec2{center.x, center.y - size * 0.56f}, size * 0.24f, color, 10);
    // Torse
    drawOrientedQuad(sdl,
                     Vec2{center.x, center.y - size * 0.26f},
                     Vec2{center.x + (walking ? size * 0.08f : 0.0f), center.y + size * 0.16f},
                     size * 0.14f, color);
    if (walking) {
        // Bras et jambes en mouvement
        drawOrientedQuad(sdl, Vec2{center.x + size * 0.04f, center.y + size * 0.14f},
                         Vec2{center.x + size * 0.36f, center.y + size * 0.62f}, size * 0.09f, color);
        drawOrientedQuad(sdl, Vec2{center.x + size * 0.02f, center.y + size * 0.14f},
                         Vec2{center.x - size * 0.32f, center.y + size * 0.62f}, size * 0.09f, color);
        drawOrientedQuad(sdl, Vec2{center.x, center.y - size * 0.16f},
                         Vec2{center.x + size * 0.30f, center.y + size * 0.06f}, size * 0.08f, color);
        drawOrientedQuad(sdl, Vec2{center.x, center.y - size * 0.16f},
                         Vec2{center.x - size * 0.28f, center.y + size * 0.10f}, size * 0.08f, color);
    } else {
        // Silhouette debout immobile (arrêt piéton)
        drawOrientedQuad(sdl, Vec2{center.x - size * 0.11f, center.y + size * 0.16f},
                         Vec2{center.x - size * 0.11f, center.y + size * 0.64f}, size * 0.09f, color);
        drawOrientedQuad(sdl, Vec2{center.x + size * 0.11f, center.y + size * 0.16f},
                         Vec2{center.x + size * 0.11f, center.y + size * 0.64f}, size * 0.09f, color);
        drawOrientedQuad(sdl, Vec2{center.x - size * 0.22f, center.y - size * 0.20f},
                         Vec2{center.x - size * 0.22f, center.y + size * 0.16f}, size * 0.08f, color);
        drawOrientedQuad(sdl, Vec2{center.x + size * 0.22f, center.y - size * 0.20f},
                         Vec2{center.x + size * 0.22f, center.y + size * 0.16f}, size * 0.08f, color);
    }
}

void drawTopDownPedestrian(SDL_Renderer* sdl,
                           Vec2 pos,
                           float walkAngle,
                           float stepPhase,
                           bool isWalking) {
    const float cs = std::cos(walkAngle);
    const float sn = std::sin(walkAngle);
    const Vec2 forward{cs, sn};
    const Vec2 side{-sn, cs};

    // Ombre portée douce
    drawFilledCircle(sdl, Vec2{pos.x + 1.8f, pos.y + 2.4f}, 4.8f, Palette::kTreeShadow, 10);

    // Balancement subtil des bras/pas pendant la marche
    const float swing = isWalking ? std::sin(stepPhase) * 2.4f : 0.0f;
    drawFilledCircle(sdl,
                     Vec2{pos.x + side.x * 3.1f + forward.x * swing,
                          pos.y + side.y * 3.1f + forward.y * swing},
                     1.7f, Color{216, 178, 36, 240}, 8);
    drawFilledCircle(sdl,
                     Vec2{pos.x - side.x * 3.1f - forward.x * swing,
                          pos.y - side.y * 3.1f - forward.y * swing},
                     1.7f, Color{216, 178, 36, 240}, 8);

    // Épaules (veste jaune haute visibilité) et tête
    drawRoundedOrientedBox(sdl, pos, walkAngle, 2.4f, 4.3f, 2.0f, Palette::kPedestrianYellow);
    drawFilledCircle(sdl, Vec2{pos.x + forward.x * 0.6f, pos.y + forward.y * 0.6f},
                     2.3f, Color{58, 48, 38, 255}, 10);
}

void drawCurvedFlare(SDL_Renderer* sdl,
                     const RoundaboutLayout& layout,
                     const BranchGeometry& br,
                     float sideSign,
                     Color color,
                     float extraWidth = 0.0f) {
    const Vec2 c = layout.center();
    const float hw = layout.roadHalfWidth() + extraWidth;
    const float baseR = layout.ringOuterRadius() - 3.0f + extraWidth;
    const float tipD = layout.crosswalkDist() + 4.0f;
    const float spread = hw + std::min(28.0f, layout.ringOuterRadius() * 0.24f);

    const Vec2 innerAnchor{c.x + br.dir.x * baseR + br.tangent.x * (hw * sideSign),
                           c.y + br.dir.y * baseR + br.tangent.y * (hw * sideSign)};
    const Vec2 baseOuter{c.x + br.dir.x * baseR + br.tangent.x * (spread * sideSign),
                         c.y + br.dir.y * baseR + br.tangent.y * (spread * sideSign)};
    const Vec2 tipOuter{c.x + br.dir.x * tipD + br.tangent.x * (hw * sideSign),
                        c.y + br.dir.y * tipD + br.tangent.y * (hw * sideSign)};
    const Vec2 ctrl{c.x + br.dir.x * (baseR + (tipD - baseR) * 0.35f) + br.tangent.x * ((hw + 4.0f) * sideSign),
                    c.y + br.dir.y * (baseR + (tipD - baseR) * 0.35f) + br.tangent.y * ((hw + 4.0f) * sideSign)};

    constexpr int kSegs = 12;
    const SDL_Color sc = toSdl(color);
    std::vector<SDL_Vertex> verts;
    std::vector<int> indices;
    verts.push_back({SDL_FPoint{innerAnchor.x, innerAnchor.y}, sc, {0.0f, 0.0f}});
    for (int i = 0; i <= kSegs; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(kSegs);
        const float u = 1.0f - t;
        const float px = u * u * baseOuter.x + 2.0f * u * t * ctrl.x + t * t * tipOuter.x;
        const float py = u * u * baseOuter.y + 2.0f * u * t * ctrl.y + t * t * tipOuter.y;
        verts.push_back({SDL_FPoint{px, py}, sc, {0.0f, 0.0f}});
    }
    for (int i = 1; i <= kSegs; ++i) {
        indices.push_back(0);
        indices.push_back(i);
        indices.push_back(i + 1);
    }
    SDL_RenderGeometry(sdl, nullptr, verts.data(), static_cast<int>(verts.size()),
                       indices.data(), static_cast<int>(indices.size()));
}

void drawTree(SDL_Renderer* sdl, Vec2 pos, float radius, int variant) {
    // Ombre portée directionnelle (soleil en haut à gauche)
    drawFilledCircle(sdl, Vec2{pos.x + radius * 0.45f, pos.y + radius * 0.55f},
                     radius * 1.12f, Palette::kTreeShadow, 16);
    drawFilledCircle(sdl, pos, radius, Palette::kTreeDark, 16);
    const float ox = (variant % 2 == 0) ? -0.15f : 0.10f;
    drawFilledCircle(sdl, Vec2{pos.x + radius * ox, pos.y - radius * 0.14f},
                     radius * 0.78f, Palette::kTreeMid, 14);
    drawFilledCircle(sdl, Vec2{pos.x - radius * 0.25f, pos.y - radius * 0.26f},
                     radius * 0.46f, Palette::kTreeLight, 12);
}

void drawLaneArrow(SDL_Renderer* sdl, Vec2 pos, Vec2 dir, Color color) {
    const Vec2 tip{pos.x + dir.x * 8.5f, pos.y + dir.y * 8.5f};
    const Vec2 back{pos.x - dir.x * 6.5f, pos.y - dir.y * 6.5f};
    const Vec2 perp{-dir.y, dir.x};
    drawOrientedQuad(sdl, back, pos, 1.4f, color);
    drawTriangle(sdl,
                 tip,
                 Vec2{pos.x + perp.x * 4.5f, pos.y + perp.y * 4.5f},
                 Vec2{pos.x - perp.x * 4.5f, pos.y - perp.y * 4.5f},
                 color);
}

void drawCentralIsland(SDL_Renderer* sdl, const RoundaboutLayout& layout) {
    const Vec2 c = layout.center();
    const float ir = layout.islandRadius();
    const int n = layout.branchCount();

    // Bordure pierre et pelouse centrale
    drawFilledCircle(sdl, c, ir - 1.0f, Palette::kCurb, 64);
    drawFilledCircle(sdl, c, ir - 5.0f, Palette::kSidewalk, 64);
    drawFilledCircle(sdl, c, ir - 10.0f, Palette::kIslandGrass, 64);

    // Haie périphérique de petits buissons
    const float hedgeR = ir - 14.0f;
    if (hedgeR > 22.0f) {
        const int bushCount = std::max(16, n * 5);
        for (int i = 0; i < bushCount; ++i) {
            const float a = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(bushCount);
            const Vec2 bPos{c.x + std::cos(a) * hedgeR, c.y + std::sin(a) * hedgeR};
            drawFilledCircle(sdl, bPos, 4.0f, (i % 2 == 0) ? Palette::kTreeDark : Palette::kTreeMid, 10);
        }
    }

    // Allées géométriques entrelacées inspirées de l'image de référence
    const float gardenR = ir - 17.0f;
    if (gardenR > 26.0f) {
        drawAnnulus(sdl, c, gardenR * 0.42f, gardenR * 0.49f, Palette::kSidewalk, 56);
        std::vector<Vec2> outerNodes;
        for (int j = 0; j < n; ++j) {
            const float aMid = RoundaboutLayout::branchAngle(j, n) + kPi / static_cast<float>(n);
            const Vec2 dir = RoundaboutLayout::unitDir(aMid);
            outerNodes.push_back(Vec2{c.x + dir.x * (gardenR * 0.88f), c.y + dir.y * (gardenR * 0.88f)});
            drawOrientedQuad(sdl,
                             Vec2{c.x + dir.x * (gardenR * 0.36f), c.y + dir.y * (gardenR * 0.36f)},
                             Vec2{c.x + dir.x * (gardenR * 0.96f), c.y + dir.y * (gardenR * 0.96f)},
                             2.2f, Palette::kSidewalk);
        }
        for (int j = 0; j < n; ++j) {
            const Vec2 p0 = outerNodes[static_cast<std::size_t>(j)];
            const Vec2 p1 = outerNodes[static_cast<std::size_t>((j + 1) % n)];
            drawOrientedQuad(sdl, p0, p1, 2.4f, Palette::kSidewalk);
        }
        // Bosquets et arbres dans chaque secteur de l'îlot
        for (int j = 0; j < n; ++j) {
            const float a = RoundaboutLayout::branchAngle(j, n);
            const Vec2 tDir = RoundaboutLayout::unitDir(a);
            drawTree(sdl, Vec2{c.x + tDir.x * (gardenR * 0.68f), c.y + tDir.y * (gardenR * 0.68f)},
                     std::clamp(gardenR * 0.14f, 5.5f, 11.5f), j);
        }
    }

    // Fontaine centrale en grès et eau texturée
    const float fRim = std::clamp(ir * 0.28f, 11.0f, 24.0f);
    drawFilledCircle(sdl, Vec2{c.x + 2.0f, c.y + 3.0f}, fRim + 1.5f, Palette::kTreeShadow, 28);
    drawFilledCircle(sdl, c, fRim, Palette::kFountainRim, 28);
    drawFilledCircle(sdl, c, fRim * 0.82f, Palette::kFountainShadow, 26);
    drawFilledCircle(sdl, c, fRim * 0.74f, Palette::kFountainWater, 26);
    drawAnnulus(sdl, c, fRim * 0.42f, fRim * 0.50f, Palette::kFountainHighlight, 22);
    drawFilledCircle(sdl, c, fRim * 0.24f, Palette::kFountainHighlight, 18);
}

void drawStaticBranchRoad(SDL_Renderer* sdl,
                          const RoundaboutLayout& layout,
                          const BranchGeometry& br) {
    const Vec2 c = layout.center();
    const float hw = layout.roadHalfWidth();
    const float sw = hw + 10.0f;
    const float len = layout.branchLength();
    const float stopD = layout.stopDist();

    const Vec2 start{c.x + br.dir.x * layout.ringMidRadius(), c.y + br.dir.y * layout.ringMidRadius()};
    const Vec2 end{c.x + br.dir.x * len, c.y + br.dir.y * len};

    // Évasements courbés (trottoirs et chaussée) pour épouser les virages fluides d'entrée/sortie
    for (const float side : {-1.0f, 1.0f}) {
        drawCurvedFlare(sdl, layout, br, side, Palette::kSidewalkBorder, 11.5f);
        drawCurvedFlare(sdl, layout, br, side, Palette::kSidewalk, 10.0f);
    }
    drawOrientedQuad(sdl, start, end, sw + 1.5f, Palette::kSidewalkBorder);
    drawOrientedQuad(sdl, start, end, sw, Palette::kSidewalk);

    for (const float side : {-1.0f, 1.0f}) {
        drawCurvedFlare(sdl, layout, br, side, Palette::kAsphaltEdge, 2.0f);
        drawCurvedFlare(sdl, layout, br, side, Palette::kAsphalt, 0.0f);
    }
    drawOrientedQuad(sdl, start, end, hw + 2.0f, Palette::kAsphaltEdge);
    drawOrientedQuad(sdl, start, end, hw, Palette::kAsphalt);

    // Bandes d'usure des pneus sur les deux voies
    for (const float sign : {-1.0f, 1.0f}) {
        const Vec2 w0{c.x + br.dir.x * stopD + br.tangent.x * (layout.laneOffset() * sign),
                      c.y + br.dir.y * stopD + br.tangent.y * (layout.laneOffset() * sign)};
        const Vec2 w1{c.x + br.dir.x * len + br.tangent.x * (layout.laneOffset() * sign),
                      c.y + br.dir.y * len + br.tangent.y * (layout.laneOffset() * sign)};
        drawOrientedQuad(sdl, w0, w1, 4.5f, Palette::kTireWear);
    }

    // Lignes médianes discontinues + flèches peintes
    for (float d = stopD + 16.0f; d < len; d += 26.0f) {
        const Vec2 p0{c.x + br.dir.x * d, c.y + br.dir.y * d};
        const Vec2 p1{c.x + br.dir.x * (d + 13.0f), c.y + br.dir.y * (d + 13.0f)};
        drawOrientedQuad(sdl, p0, p1, 1.3f, Palette::kMarkingWhite);
    }
    for (float arrowD : {stopD + 66.0f, stopD + 210.0f}) {
        const Vec2 inArrow{c.x + br.dir.x * arrowD - br.tangent.x * layout.laneOffset(),
                           c.y + br.dir.y * arrowD - br.tangent.y * layout.laneOffset()};
        const Vec2 outArrow{c.x + br.dir.x * arrowD + br.tangent.x * layout.laneOffset(),
                            c.y + br.dir.y * arrowD + br.tangent.y * layout.laneOffset()};
        drawLaneArrow(sdl, inArrow, Vec2{-br.dir.x, -br.dir.y}, Color{238, 236, 228, 130});
        drawLaneArrow(sdl, outArrow, br.dir, Color{238, 236, 228, 130});
    }

    // Ligne d'arrêt et passage piéton zébré
    drawOrientedQuad(sdl, br.stopLineStart, br.stopLineEnd, 2.2f, Palette::kMarkingWhite);
    const float cwW = layout.crosswalkWidth();
    const int stripes = 5;
    for (int s = 0; s < stripes; ++s) {
        const float frac = -0.82f + (1.64f * static_cast<float>(s)) / static_cast<float>(stripes - 1);
        const Vec2 lat{br.tangent.x * hw * frac, br.tangent.y * hw * frac};
        const Vec2 a{br.crosswalkCenter.x + lat.x - br.dir.x * (cwW * 0.4f),
                     br.crosswalkCenter.y + lat.y - br.dir.y * (cwW * 0.4f)};
        const Vec2 b{br.crosswalkCenter.x + lat.x + br.dir.x * (cwW * 0.4f),
                     br.crosswalkCenter.y + lat.y + br.dir.y * (cwW * 0.4f)};
        drawOrientedQuad(sdl, a, b, 2.5f, Palette::kCrosswalkWhite);
    }

    // Îlot séparateur triangulaire
    drawTriangle(sdl, br.splitterTip, br.splitterLeft, br.splitterRight, Palette::kCurb);
    const Vec2 triCentroid{
        (br.splitterTip.x + br.splitterLeft.x + br.splitterRight.x) / 3.0f,
        (br.splitterTip.y + br.splitterLeft.y + br.splitterRight.y) / 3.0f
    };
    auto shrink = [&](Vec2 v) {
        return Vec2{triCentroid.x + (v.x - triCentroid.x) * 0.72f,
                    triCentroid.y + (v.y - triCentroid.y) * 0.72f};
    };
    drawTriangle(sdl, shrink(br.splitterTip), shrink(br.splitterLeft), shrink(br.splitterRight), Palette::kIslandGrass);
}

void drawBoulevardTrees(SDL_Renderer* sdl, const RoundaboutLayout& layout) {
    const Vec2 c = layout.center();
    const float hw = layout.roadHalfWidth();
    const int n = layout.branchCount();
    const float minAngleClearance = (2.0f * kPi) / static_cast<float>(n);

    // Arbres alignés le long des trottoirs de chaque branche (comme l'image de référence)
    const float treeSideOffset = hw + 17.0f;
    const float startD = layout.stopDist() + 46.0f;
    for (const auto& br : layout.branches()) {
        int idx = 0;
        for (float d = startD; d < layout.branchLength() * 0.78f; d += 46.0f) {
            for (const float side : {-1.0f, 1.0f}) {
                const Vec2 pos{c.x + br.dir.x * d + br.tangent.x * (treeSideOffset * side),
                               c.y + br.dir.y * d + br.tangent.y * (treeSideOffset * side)};
                if (pos.x >= -30.0f && pos.x <= layout.windowWidth() + 30.0f &&
                    pos.y >= -30.0f && pos.y <= layout.windowHeight() + 30.0f) {
                    drawTree(sdl, pos, 9.5f + static_cast<float>((idx + br.index) % 3) * 1.4f, idx + br.index);
                }
            }
            ++idx;
        }
    }

    // Bosquets additionnels dans les espaces verts entre branches
    for (int j = 0; j < n; ++j) {
        const float a0 = RoundaboutLayout::branchAngle(j, n);
        const float a1 = RoundaboutLayout::branchAngle(j + 1, n);
        const float aMid = (a0 + a1) * 0.5f;
        for (const float rad : {layout.ringOuterRadius() + 130.0f, layout.ringOuterRadius() + 250.0f}) {
            if (rad * minAngleClearance < hw * 3.0f) continue;
            const Vec2 dir = RoundaboutLayout::unitDir(aMid);
            const Vec2 pos{c.x + dir.x * rad, c.y + dir.y * rad};
            if (pos.x >= -30.0f && pos.x <= layout.windowWidth() + 30.0f &&
                pos.y >= -30.0f && pos.y <= layout.windowHeight() + 30.0f) {
                drawTree(sdl, pos, 14.0f, j);
            }
        }
    }
}

float wrapAngleDiff(float target, float current) {
    float diff = std::fmod(target - current + kPi, 2.0f * kPi);
    if (diff < 0.0f) diff += 2.0f * kPi;
    return diff - kPi;
}

} // namespace

Renderer::~Renderer() {
    releaseTextures();
}

void Renderer::releaseTextures() const {
    if (staticSceneTex_) { SDL_DestroyTexture(staticSceneTex_); staticSceneTex_ = nullptr; }
    if (texGrain_) { SDL_DestroyTexture(texGrain_); texGrain_ = nullptr; }
    if (texGrass_) { SDL_DestroyTexture(texGrass_); texGrass_ = nullptr; }
}

void Renderer::ensureProceduralTextures(SDL_Renderer* sdl) const {
    if (!texGrass_) texGrass_ = createGrassTexture(sdl);
    if (!texGrain_) texGrain_ = createGrainTexture(sdl);
}

void Renderer::ensureStaticScene(SDL_Renderer* sdl, const RoundaboutLayout& layout) const {
    const int w = static_cast<int>(layout.windowWidth());
    const int h = static_cast<int>(layout.windowHeight());
    if (staticSceneTex_ && cachedWidth_ == w && cachedHeight_ == h &&
        cachedBranches_ == layout.branchCount() &&
        std::abs(cachedCenterX_ - layout.center().x) < 0.5f) {
        return;
    }

    ensureProceduralTextures(sdl);
    if (staticSceneTex_) {
        SDL_DestroyTexture(staticSceneTex_);
        staticSceneTex_ = nullptr;
    }
    staticSceneTex_ = SDL_CreateTexture(sdl, SDL_PIXELFORMAT_RGBA8888,
                                        SDL_TEXTUREACCESS_TARGET, w, h);
    if (!staticSceneTex_) return;

    cachedWidth_ = w;
    cachedHeight_ = h;
    cachedBranches_ = layout.branchCount();
    cachedCenterX_ = layout.center().x;

    SDL_SetRenderTarget(sdl, staticSceneTex_);
    SDL_SetRenderDrawBlendMode(sdl, SDL_BLENDMODE_BLEND);

    // 1. Pelouse texturée procédurale sur tout l'écran
    tileTexture(sdl, texGrass_, w, h);

    // 2. Couronne extérieure du rond-point (trottoir, bordures, chaussée)
    const Vec2 c = layout.center();
    const float ir = layout.islandRadius();
    const float orad = layout.ringOuterRadius();
    drawAnnulus(sdl, c, ir - 11.0f, orad + 12.0f, Palette::kSidewalkBorder, 90);
    drawAnnulus(sdl, c, ir - 9.0f, orad + 10.0f, Palette::kSidewalk, 90);
    drawAnnulus(sdl, c, ir - 2.0f, orad + 2.0f, Palette::kAsphaltEdge, 90);
    drawAnnulus(sdl, c, ir, orad, Palette::kAsphalt, 90);

    // 3. Chaussées des n branches continues jusqu'aux bords de fenêtre
    for (const auto& br : layout.branches()) {
        drawStaticBranchRoad(sdl, layout, br);
    }

    // 4. Re-dessine l'anneau par-dessus les jonctions pour des courbes impeccables
    drawAnnulus(sdl, c, ir, orad, Palette::kAsphalt, 90);
    drawAnnulus(sdl, c, layout.ringMidRadius() - 5.0f, layout.ringMidRadius() + 5.0f,
                Palette::kTireWear, 84);
    drawAnnulus(sdl, c, layout.ringMidRadius() - 0.9f, layout.ringMidRadius() + 0.9f,
                Color{238, 236, 228, 78}, 72);

    // 5. Micro-grain d'agrégat sur toute la voirie et les trottoirs
    tileTexture(sdl, texGrain_, w, h);

    // 6. Îlot central (allées géométriques, haie, arbres et fontaine) + arbres des boulevards
    drawCentralIsland(sdl, layout);
    drawBoulevardTrees(sdl, layout);

    SDL_SetRenderTarget(sdl, nullptr);
}

VehiclePose Renderer::smoothPose(int vehicleId, const VehiclePose& target, double dt) const {
    const auto it = smoothedPoses_.find(vehicleId);
    if (it == smoothedPoses_.end() || dt <= 0.0) {
        smoothedPoses_[vehicleId] = target;
        return target;
    }
    const float dist = std::hypot(target.pos.x - it->second.pos.x, target.pos.y - it->second.pos.y);
    if (dist > 140.0f) {
        it->second = target;
        return target;
    }
    const float clampedDt = static_cast<float>(std::min(dt, 0.1));
    const float posAlpha = 1.0f - std::exp(-24.0f * clampedDt);
    const float angAlpha = 1.0f - std::exp(-20.0f * clampedDt);
    it->second.pos.x += (target.pos.x - it->second.pos.x) * posAlpha;
    it->second.pos.y += (target.pos.y - it->second.pos.y) * posAlpha;
    it->second.angleRad += wrapAngleDiff(target.angleRad, it->second.angleRad) * angAlpha;
    it->second.rightSignal = target.rightSignal;
    return it->second;
}

void Renderer::updatePedestrianAnims(const app::Snapshot& snap, double simDt) const {
    const auto n = static_cast<std::size_t>(std::max(0, snap.branchCount));
    if (pedAnims_.size() != n) {
        pedAnims_.assign(n, PedBranchAnim{});
    }
    for (std::size_t j = 0; j < n; ++j) {
        auto& anim = pedAnims_[j];
        const int crossing = (j < snap.pedestriansCrossingPerBranch.size())
                                 ? snap.pedestriansCrossingPerBranch[j] : 0;
        const int desired = std::min(crossing, 10);

        if (desired <= 0) {
            anim.walkers.clear();
            anim.lastCrossingCount = 0;
            continue;
        }

        if (static_cast<int>(anim.walkers.size()) < desired) {
            for (int i = static_cast<int>(anim.walkers.size()); i < desired; ++i) {
                PedWalker w;
                const float fi = static_cast<float>(i);
                const float side = (i % 2 == 0) ? 1.0f : -1.0f;
                w.direction = side;
                // Départ échelonné depuis chaque trottoir pour une traversée naturelle en groupe.
                w.progress = std::fmod(fi * 0.17f, 0.35f);
                w.speed = 0.20f + std::fmod(fi * 0.037f, 0.10f);
                w.laneOffset = -0.58f + std::fmod(fi * 0.31f, 1.16f);
                w.stepPhase = fi * 1.4f;
                anim.walkers.push_back(w);
            }
        } else if (static_cast<int>(anim.walkers.size()) > desired) {
            anim.walkers.resize(static_cast<std::size_t>(desired));
        }

        if (simDt > 0.0) {
            const float fdt = static_cast<float>(std::min(simDt, 0.25));
            for (auto& w : anim.walkers) {
                w.progress += w.speed * fdt;
                if (w.progress > 1.0f) {
                    w.progress -= 1.0f;
                    w.direction = -w.direction;
                }
                w.stepPhase += 11.5f * fdt;
            }
        }
        anim.lastCrossingCount = desired;
    }
}

void Renderer::renderScene(SDL_Renderer* sdl,
                           const TextRenderer& text,
                           const RoundaboutLayout& layout,
                           const app::Snapshot& snap,
                           double animClockSeconds,
                           double frameDtSeconds) const {
    const bool resetDetected = (snap.timeSeconds + 1e-6 < lastSimTime_ || snap.branchCount != cachedBranches_);
    double simDt = 0.0;
    if (resetDetected) {
        smoothedPoses_.clear();
        pedAnims_.clear();
    } else if (lastSimTime_ >= 0.0) {
        simDt = std::max(0.0, snap.timeSeconds - lastSimTime_);
    }
    lastSimTime_ = snap.timeSeconds;

    ensureStaticScene(sdl, layout);
    if (staticSceneTex_) {
        SDL_RenderCopy(sdl, staticSceneTex_, nullptr, nullptr);
    }

    updatePedestrianAnims(snap, simDt);

    SDL_SetRenderDrawBlendMode(sdl, SDL_BLENDMODE_BLEND);
    drawDynamicOverlay(sdl, text, layout, snap, animClockSeconds);
    if (snap.deadlockDetected) {
        drawDeadlockCircuit(sdl, layout, animClockSeconds);
    }
    drawPedestrians(sdl, layout, snap);
    drawVehicles(sdl, text, layout, snap, animClockSeconds, frameDtSeconds);
}

void Renderer::drawTrafficLights(SDL_Renderer* sdl,
                                 const BranchGeometry& br,
                                 const app::BranchLightView& light,
                                 double animClockSeconds) const {
    const float perpAngle = std::atan2(br.tangent.y, br.tangent.x);
    const bool blinkOn = std::fmod(animClockSeconds * 4.0, 2.0) < 1.0;

    // 1. Feu VÉHICULE (F_j) : boîtier rectangulaire allongé à 3 optiques + potence sur trottoir.
    drawOrientedQuad(sdl, br.vehiclePolePos, br.vehicleLightPos, 2.1f, Color{20, 22, 28, 120});
    drawOrientedQuad(sdl, br.vehiclePolePos, br.vehicleLightPos, 1.4f, Palette::kSignalPole);
    drawFilledCircle(sdl, Vec2{br.vehiclePolePos.x + 1.5f, br.vehiclePolePos.y + 2.0f},
                     3.6f, Palette::kVehicleShadow, 12);
    drawFilledCircle(sdl, br.vehiclePolePos, 3.0f, Palette::kSignalPole, 12);

    const float vHalfLen = 11.8f;
    const float vHalfW = 4.6f;
    drawRoundedOrientedBox(sdl, Vec2{br.vehicleLightPos.x + 2.0f, br.vehicleLightPos.y + 2.6f},
                           perpAngle, vHalfLen + 1.0f, vHalfW + 1.0f, 3.2f, Palette::kVehicleShadow);
    drawRoundedOrientedBox(sdl, br.vehicleLightPos, perpAngle, vHalfLen + 1.0f, vHalfW + 1.0f, 3.0f,
                           Palette::kSignalBezel);
    drawRoundedOrientedBox(sdl, br.vehicleLightPos, perpAngle, vHalfLen, vHalfW, 2.5f,
                           Palette::kSignalHousing);

    const bool isRed = (light.vehicleLight == app::VehicleLightColor::Red);
    const bool isOrange = (light.vehicleLight == app::VehicleLightColor::Orange);
    const bool isGreen = (light.vehicleLight == app::VehicleLightColor::Green);

    const float lensOffsets[3] = {-7.2f, 0.0f, 7.2f};
    const Color dimColors[3] = {Palette::kLightRedDim, Palette::kLightOrangeDim, Palette::kLightGreenDim};
    const Color litColors[3] = {Palette::kLightRed, Palette::kLightOrange, Palette::kLightGreen};
    const bool activeFlags[3] = {isRed, isOrange, isGreen};

    for (int i = 0; i < 3; ++i) {
        const Vec2 lp{br.vehicleLightPos.x + br.tangent.x * lensOffsets[i],
                      br.vehicleLightPos.y + br.tangent.y * lensOffsets[i]};
        if (activeFlags[i]) {
            Color halo = litColors[i];
            halo.a = 95;
            drawFilledCircle(sdl, lp, 5.8f, halo, 16);
            drawFilledCircle(sdl, lp, 3.2f, litColors[i], 14);
            drawFilledCircle(sdl, Vec2{lp.x - 0.8f, lp.y - 0.8f}, 1.1f, Color{255, 255, 255, 210}, 8);
        } else {
            drawFilledCircle(sdl, lp, 3.0f, dimColors[i], 14);
        }
    }

    // 2. Feu PIÉTON (G_j) : boîtier carré compact bordé clair avec pictogramme silhouette.
    drawOrientedQuad(sdl, br.pedPolePos, br.pedLightPos, 1.5f, Palette::kSignalPole);
    drawFilledCircle(sdl, Vec2{br.pedPolePos.x + 1.4f, br.pedPolePos.y + 1.8f},
                     2.8f, Palette::kVehicleShadow, 10);
    drawFilledCircle(sdl, br.pedPolePos, 2.5f, Palette::kSignalPole, 10);

    const float pSize = 7.4f;
    const Vec2 pPos = br.pedLightPos;
    drawRoundedOrientedBox(sdl, Vec2{pPos.x + 1.8f, pPos.y + 2.4f}, 0.0f, pSize + 1.0f, pSize + 1.0f, 3.0f,
                           Palette::kVehicleShadow);
    drawRoundedOrientedBox(sdl, pPos, 0.0f, pSize + 1.0f, pSize + 1.0f, 3.0f, Palette::kSignalPedBezel);
    drawRoundedOrientedBox(sdl, pPos, 0.0f, pSize, pSize, 2.4f, Palette::kSignalHousing);

    const bool pedWalk = (light.pedLight == app::PedLightColor::Walk);
    const bool pedFlash = (light.pedLight == app::PedLightColor::Flashing);
    if (pedWalk || pedFlash) {
        const bool lit = pedWalk || blinkOn;
        const Color bg = lit ? Color{22, 92, 52, 240} : Color{48, 44, 24, 220};
        const Color fg = lit ? Palette::kLightGreen : Color{118, 128, 72, 200};
        if (lit) {
            drawFilledCircle(sdl, pPos, 11.5f, Color{46, 232, 128, 75}, 18);
        }
        drawRoundedOrientedBox(sdl, pPos, 0.0f, pSize - 1.3f, pSize - 1.3f, 1.8f, bg);
        drawPedestrianFigure(sdl, pPos, 6.2f, fg, true);
    } else {
        drawFilledCircle(sdl, pPos, 10.5f, Color{255, 72, 68, 60}, 16);
        drawRoundedOrientedBox(sdl, pPos, 0.0f, pSize - 1.3f, pSize - 1.3f, 1.8f, Color{88, 22, 24, 240});
        drawPedestrianFigure(sdl, pPos, 6.2f, Palette::kLightRed, false);
    }
}

void Renderer::drawDynamicOverlay(SDL_Renderer* sdl,
                                  const TextRenderer& text,
                                  const RoundaboutLayout& layout,
                                  const app::Snapshot& snap,
                                  double animClockSeconds) const {
    const Vec2 c = layout.center();
    const float hw = layout.roadHalfWidth();
    const float stopD = layout.stopDist();

    for (const auto& br : layout.branches()) {
        const auto sj = static_cast<std::size_t>(br.index);

        // Bande d'état du passage piéton (vert si occupé, rouge sinon)
        const bool pedBusy = sj < snap.pedestriansCrossingPerBranch.size() &&
                             snap.pedestriansCrossingPerBranch[sj] > 0;
        const Color bandColor = pedBusy ? Palette::kCrosswalkPedGreen : Palette::kCrosswalkPedRed;
        drawOrientedQuad(sdl,
                         Vec2{br.crosswalkCenter.x - br.tangent.x * hw, br.crosswalkCenter.y - br.tangent.y * hw},
                         Vec2{br.crosswalkCenter.x + br.tangent.x * hw, br.crosswalkCenter.y + br.tangent.y * hw},
                         2.0f, bandColor);

        // Entrée inhibée par une urgence : hachures rouges
        if (sj < snap.inhibitedBranches.size() && snap.inhibitedBranches[sj]) {
            for (float d = stopD + 8.0f; d < stopD + 96.0f; d += 12.0f) {
                const Vec2 hA{c.x + br.dir.x * d - br.tangent.x * (hw * 0.9f),
                              c.y + br.dir.y * d - br.tangent.y * (hw * 0.9f)};
                const Vec2 hB{c.x + br.dir.x * (d + 8.0f) - br.tangent.x * 2.0f,
                              c.y + br.dir.y * (d + 8.0f) - br.tangent.y * 2.0f};
                drawOrientedQuad(sdl, hA, hB, 2.2f, Palette::kInhibitedRed);
            }
        }

        // Feux véhicule (3 optiques) et piéton (pictogramme silhouette)
        if (sj < snap.lights.size()) {
            drawTrafficLights(sdl, br, snap.lights[sj], animClockSeconds);
        }

        // Étiquette de branche B_j
        const float lblDist = stopD + 36.0f;
        const Vec2 lblPos{c.x + br.dir.x * lblDist + br.tangent.x * (hw + 24.0f),
                          c.y + br.dir.y * lblDist + br.tangent.y * (hw + 24.0f)};
        drawFilledCircle(sdl, Vec2{lblPos.x - 10.0f, lblPos.y + 6.0f}, 5.0f,
                         Palette::branchDestinationColor(br.index, snap.branchCount), 12);
        text.drawText("B" + std::to_string(br.index),
                      static_cast<int>(lblPos.x), static_cast<int>(lblPos.y),
                      Palette::kTextPrimary, TextRenderer::Size::Small);
    }

    // Étiquettes d'occupation des arcs a_k
    for (int k = 0; k < layout.branchCount(); ++k) {
        const Vec2 mp = layout.arcMidpoint(k);
        const int occ = (static_cast<std::size_t>(k) < snap.arcOccupancies.size())
                            ? snap.arcOccupancies[static_cast<std::size_t>(k)] : 0;
        text.drawText("a" + std::to_string(k) + " (" + std::to_string(occ) + ")",
                      static_cast<int>(mp.x - 14.0f), static_cast<int>(mp.y - 6.0f),
                      Color{236, 238, 244, 195}, TextRenderer::Size::Small);
    }
}

void Renderer::drawDeadlockCircuit(SDL_Renderer* sdl,
                                   const RoundaboutLayout& layout,
                                   double animClockSeconds) const {
    const float pulse = static_cast<float>(0.5 + 0.5 * std::sin(animClockSeconds * 7.0));
    const Color col{static_cast<std::uint8_t>(170 + 85 * pulse), 44, 44, 220};
    const int n = layout.branchCount();
    for (int k = 0; k < n; ++k) {
        drawOrientedQuad(sdl, layout.arcMidpoint(k), layout.arcMidpoint((k + 1) % n), 2.8f, col);
    }
}

void Renderer::drawPedestrians(SDL_Renderer* sdl,
                               const RoundaboutLayout& layout,
                               const app::Snapshot& snap) const {
    const float hw = layout.roadHalfWidth();
    const float cwHalf = layout.crosswalkWidth() * 0.36f;

    for (const auto& br : layout.branches()) {
        const auto sj = static_cast<std::size_t>(br.index);
        const int waiting = (sj < snap.pedestriansWaitingPerBranch.size())
                                ? snap.pedestriansWaitingPerBranch[sj] : 0;

        // Piétons en attente sur le trottoir, tournés vers le passage piéton.
        const float waitAngle = std::atan2(br.tangent.y, br.tangent.x);
        for (int p = 0; p < std::min(waiting, 8); ++p) {
            const float offset = hw + 8.5f + static_cast<float>(p % 2) * 7.5f;
            const float along = static_cast<float>(p / 2) * 7.5f - 9.0f;
            const Vec2 pos{br.crosswalkCenter.x - br.tangent.x * offset + br.dir.x * along,
                           br.crosswalkCenter.y - br.tangent.y * offset + br.dir.y * along};
            drawTopDownPedestrian(sdl, pos, waitAngle, 0.0f, false);
        }

        // Piétons en traversée animés fluidement d'un trottoir à l'autre.
        if (sj < pedAnims_.size()) {
            const float span = hw + 6.0f;
            for (const auto& w : pedAnims_[sj].walkers) {
                const float ease = w.progress * w.progress * (3.0f - 2.0f * w.progress);
                const float lat = (-span + 2.0f * span * ease) * w.direction;
                const float along = w.laneOffset * cwHalf;
                const Vec2 pos{br.crosswalkCenter.x + br.tangent.x * lat + br.dir.x * along,
                               br.crosswalkCenter.y + br.tangent.y * lat + br.dir.y * along};
                const float walkAngle = std::atan2(br.tangent.y * w.direction, br.tangent.x * w.direction);
                drawTopDownPedestrian(sdl, pos, walkAngle, w.stepPhase, true);
            }
        }
    }
}

void Renderer::drawVehicles(SDL_Renderer* sdl,
                            const TextRenderer& text,
                            const RoundaboutLayout& layout,
                            const app::Snapshot& snap,
                            double animClockSeconds,
                            double frameDtSeconds) const {
    std::unordered_set<int> aliveIds;
    const bool emergencyBlink = std::fmod(animClockSeconds * 6.0, 2.0) < 1.0;
    const bool signalBlink = std::fmod(animClockSeconds * 3.5, 2.0) < 1.0;
    const float deadlockPulse = static_cast<float>(0.5 + 0.5 * std::sin(animClockSeconds * 8.0));

    for (const auto& v : snap.vehicles) {
        aliveIds.insert(v.id);
        const VehiclePose targetPose = layout.vehiclePose(v);
        const VehiclePose pose = smoothPose(v.id, targetPose, frameDtSeconds);
        const bool isEmergency = (v.category == app::VehicleKindView::Emergency);
        const bool isStopped = (v.waitState != app::WaitStateView::None ||
                                v.phase == app::VehiclePhaseView::Queued ||
                                v.phase == app::VehiclePhaseView::ExitStorage);

        drawOrientedBox(sdl, Vec2{pose.pos.x + 2.2f, pose.pos.y + 2.8f}, pose.angleRad,
                        11.2f, 6.2f, Palette::kVehicleShadow);

        if (isEmergency && emergencyBlink) {
            drawFilledCircle(sdl, pose.pos, 18.0f, Palette::kEmergencyHalo, 18);
        }

        std::optional<Color> outline;
        if (v.inDeadlockCycle) {
            outline = Color{
                static_cast<std::uint8_t>(Palette::kDeadlockPulseDark.r +
                    (Palette::kDeadlockPulseBright.r - Palette::kDeadlockPulseDark.r) * deadlockPulse),
                32, 32, 255
            };
        } else if (v.waitState == app::WaitStateView::NoCredit) {
            outline = Palette::kOutlineNoCredit;
        } else if (v.waitState != app::WaitStateView::None) {
            outline = Palette::kOutlineWaiting;
        } else if (isEmergency) {
            if (v.emergencyKind == app::EmergencyKindView::Police) outline = Palette::kTrimPolice;
            else if (v.emergencyKind == app::EmergencyKindView::Fire) outline = Palette::kTrimFire;
            else outline = Palette::kTrimAmbulance;
        }
        if (outline.has_value()) {
            drawRoundedOrientedBox(sdl, pose.pos, pose.angleRad, 12.6f, 7.8f, 3.2f, *outline);
        }

        const Color bodyColor = isEmergency ? Palette::kVehicleEmergency : Palette::kVehicleNormal;
        const Color roofColor = isEmergency ? Palette::kVehicleEmergencyRoof : Palette::kVehicleNormalRoof;
        drawRoundedOrientedBox(sdl, pose.pos, pose.angleRad, 10.6f, 5.8f, 2.5f, bodyColor);

        const float cs = std::cos(pose.angleRad);
        const float sn = std::sin(pose.angleRad);
        drawRoundedOrientedBox(sdl, Vec2{pose.pos.x - cs * 0.8f, pose.pos.y - sn * 0.8f},
                               pose.angleRad, 5.6f, 4.4f, 1.4f, Palette::kVehicleGlass);
        drawRoundedOrientedBox(sdl, Vec2{pose.pos.x - cs * 1.3f, pose.pos.y - sn * 1.3f},
                               pose.angleRad, 3.2f, 3.8f, 1.2f, roofColor);

        const Vec2 perp{-sn, cs};
        const Vec2 frontCenter{pose.pos.x + cs * 10.2f, pose.pos.y + sn * 10.2f};
        drawFilledCircle(sdl, Vec2{frontCenter.x + perp.x * 3.4f, frontCenter.y + perp.y * 3.4f},
                         1.6f, Palette::kHeadlightGlow, 8);
        drawFilledCircle(sdl, Vec2{frontCenter.x - perp.x * 3.4f, frontCenter.y - perp.y * 3.4f},
                         1.6f, Palette::kHeadlightGlow, 8);

        if (isStopped) {
            const Vec2 rearCenter{pose.pos.x - cs * 10.2f, pose.pos.y - sn * 10.2f};
            drawFilledCircle(sdl, Vec2{rearCenter.x + perp.x * 3.4f, rearCenter.y + perp.y * 3.4f},
                             1.8f, Palette::kBrakelightGlow, 8);
            drawFilledCircle(sdl, Vec2{rearCenter.x - perp.x * 3.4f, rearCenter.y - perp.y * 3.4f},
                             1.8f, Palette::kBrakelightGlow, 8);
        }

        // Clignotant droit ambre en entrée ou sortie de rond-point
        if (pose.rightSignal && signalBlink) {
            const Vec2 rearRight{pose.pos.x - cs * 9.5f + perp.x * 5.0f,
                                 pose.pos.y - sn * 9.5f + perp.y * 5.0f};
            const Vec2 frontRight{pose.pos.x + cs * 9.5f + perp.x * 5.0f,
                                  pose.pos.y + sn * 9.5f + perp.y * 5.0f};
            drawFilledCircle(sdl, frontRight, 2.2f, Palette::kTurnSignalAmber, 8);
            drawFilledCircle(sdl, rearRight, 2.2f, Palette::kTurnSignalAmber, 8);
        }

        if (isEmergency) {
            const Color strobeA = emergencyBlink ? Palette::kVehicleEmergency : Palette::kTrimPolice;
            const Color strobeB = emergencyBlink ? Palette::kTrimPolice : Palette::kVehicleEmergency;
            drawFilledCircle(sdl, Vec2{pose.pos.x + perp.x * 2.0f, pose.pos.y + perp.y * 2.0f},
                             1.9f, strobeA, 8);
            drawFilledCircle(sdl, Vec2{pose.pos.x - perp.x * 2.0f, pose.pos.y - perp.y * 2.0f},
                             1.9f, strobeB, 8);
        }

        const Color destColor = Palette::branchDestinationColor(v.destination, snap.branchCount);
        drawFilledCircle(sdl, Vec2{pose.pos.x + 11.5f, pose.pos.y - 12.0f}, 4.0f, destColor, 12);
        const std::string tag = (isEmergency ? "E" : "V") + std::to_string(v.id);
        text.drawText(tag, static_cast<int>(pose.pos.x - 10.0f), static_cast<int>(pose.pos.y - 21.0f),
                      Palette::kTextPrimary, TextRenderer::Size::Small);
    }

    for (auto it = smoothedPoses_.begin(); it != smoothedPoses_.end();) {
        if (aliveIds.find(it->first) == aliveIds.end()) {
            it = smoothedPoses_.erase(it);
        } else {
            ++it;
        }
    }
}

} // namespace ui
