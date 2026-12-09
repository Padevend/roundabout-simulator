#include "Renderer.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

namespace ui {

namespace {

constexpr float kPi = 3.14159265358979323846f;

SDL_Color toSdl(Color c) {
    return SDL_Color{c.r, c.g, c.b, c.a};
}

void drawFilledCircle(SDL_Renderer* sdl, Vec2 center, float radius, Color color, int segments = 32) {
    if (radius <= 0.5f || segments < 3) return;
    std::vector<SDL_Vertex> verts;
    std::vector<int> indices;
    verts.reserve(static_cast<std::size_t>(segments + 1));
    indices.reserve(static_cast<std::size_t>(segments * 3));

    const SDL_Color sc = toSdl(color);
    verts.push_back({SDL_FPoint{center.x, center.y}, sc, SDL_FPoint{0.0f, 0.0f}});
    for (int i = 0; i < segments; ++i) {
        const float a = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(segments);
        verts.push_back({
            SDL_FPoint{center.x + std::cos(a) * radius, center.y + std::sin(a) * radius},
            sc, SDL_FPoint{0.0f, 0.0f}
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
                 int segments = 64) {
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

void drawOrientedQuad(SDL_Renderer* sdl,
                      Vec2 start,
                      Vec2 end,
                      float halfWidth,
                      Color color) {
    const float dx = end.x - start.x;
    const float dy = end.y - start.y;
    const float len = std::hypot(dx, dy);
    if (len < 0.5f) return;
    const Vec2 mid{(start.x + end.x) * 0.5f, (start.y + end.y) * 0.5f};
    drawOrientedBox(sdl, mid, std::atan2(dy, dx), len * 0.5f, halfWidth, color);
}

void drawTree(SDL_Renderer* sdl, Vec2 pos, float radius) {
    drawFilledCircle(sdl, Vec2{pos.x + 3.0f, pos.y + 4.0f}, radius * 1.05f, Palette::kTreeShadow, 16);
    drawFilledCircle(sdl, pos, radius, Palette::kTreeDark, 16);
    drawFilledCircle(sdl, Vec2{pos.x - radius * 0.2f, pos.y - radius * 0.2f}, radius * 0.65f, Palette::kTreeLight, 14);
}

} // namespace

void Renderer::renderScene(SDL_Renderer* sdl,
                           const TextRenderer& text,
                           const RoundaboutLayout& layout,
                           const app::Snapshot& snap,
                           double animClockSeconds) const {
    SDL_SetRenderDrawBlendMode(sdl, SDL_BLENDMODE_BLEND);
    drawBackgroundAndTrees(sdl, layout);
    drawBranches(sdl, text, layout, snap, animClockSeconds);
    drawRingAndIsland(sdl, text, layout, snap);
    if (snap.deadlockDetected) {
        drawDeadlockCircuit(sdl, layout, snap, animClockSeconds);
    }
    drawPedestrians(sdl, layout, snap);
    drawVehicles(sdl, text, layout, snap, animClockSeconds);
}

void Renderer::drawBackgroundAndTrees(SDL_Renderer* sdl,
                                      const RoundaboutLayout& layout) const {
    const Vec2 c = layout.center();
    const int w = static_cast<int>(c.x * 2.0f);
    const int h = static_cast<int>(c.y * 2.0f);

    fillRect(sdl, SDL_Rect{0, 0, w, h}, Palette::kGrass);

    // Bandes discrètes de tonte de pelouse
    setDrawColor(sdl, Palette::kGrassAccent);
    for (int x = 0; x < w; x += 36) {
        fillRect(sdl, SDL_Rect{x, 0, 18, h}, Palette::kGrassAccent);
    }

    // Arbres procéduraux entre les secteurs de branches pour tout n.
    const int n = layout.branchCount();
    for (int j = 0; j < n; ++j) {
        const float a0 = RoundaboutLayout::branchAngle(j, n);
        const float a1 = RoundaboutLayout::branchAngle(j + 1, n);
        const float aMid = (a0 + a1) * 0.5f;
        const Vec2 dir = RoundaboutLayout::unitDir(aMid);
        const float r1 = layout.ringOuterRadius() + 75.0f;
        const float r2 = layout.ringOuterRadius() + 145.0f;
        drawTree(sdl, Vec2{c.x + dir.x * r1, c.y + dir.y * r1}, 13.0f);
        drawTree(sdl, Vec2{c.x + dir.x * r2, c.y + dir.y * r2}, 16.0f);
    }
}

void Renderer::drawBranches(SDL_Renderer* sdl,
                            const TextRenderer& text,
                            const RoundaboutLayout& layout,
                            const app::Snapshot& snap,
                            double animClockSeconds) const {
    const Vec2 c = layout.center();
    const float hw = layout.roadHalfWidth();
    const float sw = hw + 8.0f;
    const float len = layout.branchLength();
    const auto& branches = layout.branches();

    for (const auto& br : branches) {
        const Vec2 start{c.x + br.dir.x * (layout.ringMidRadius()), c.y + br.dir.y * (layout.ringMidRadius())};
        const Vec2 end{c.x + br.dir.x * len, c.y + br.dir.y * len};

        // Trottoirs puis chaussée
        drawOrientedQuad(sdl, start, end, sw, Palette::kSidewalk);
        drawOrientedQuad(sdl, start, end, hw, Palette::kAsphalt);

        // Ligne médiane discontinue entre voie entrante et sortante
        const float stopD = layout.crosswalkDist() + layout.crosswalkWidth() * 0.6f + 8.0f;
        for (float d = stopD + 14.0f; d < len - 12.0f; d += 22.0f) {
            const Vec2 p0{c.x + br.dir.x * d, c.y + br.dir.y * d};
            const Vec2 p1{c.x + br.dir.x * std::min(len - 4.0f, d + 11.0f),
                          c.y + br.dir.y * std::min(len - 4.0f, d + 11.0f)};
            drawOrientedQuad(sdl, p0, p1, 1.4f, Palette::kMarkingWhite);
        }

        // Ligne d'arrêt sur la voie entrante
        drawOrientedQuad(sdl, br.stopLineStart, br.stopLineEnd, 2.0f, Palette::kMarkingWhite);

        // Passage piéton en retrait (rayures zébrées) + bande d'état vert/rouge
        const float cwW = layout.crosswalkWidth();
        const int stripes = 5;
        for (int s = 0; s < stripes; ++s) {
            const float frac = -0.82f + (1.64f * static_cast<float>(s)) / static_cast<float>(stripes - 1);
            const Vec2 lat{br.tangent.x * hw * frac, br.tangent.y * hw * frac};
            const Vec2 a{br.crosswalkCenter.x + lat.x - br.dir.x * (cwW * 0.4f),
                         br.crosswalkCenter.y + lat.y - br.dir.y * (cwW * 0.4f)};
            const Vec2 b{br.crosswalkCenter.x + lat.x + br.dir.x * (cwW * 0.4f),
                         br.crosswalkCenter.y + lat.y + br.dir.y * (cwW * 0.4f)};
            drawOrientedQuad(sdl, a, b, 2.4f, Palette::kCrosswalkWhite);
        }
        const bool pedBusy = static_cast<std::size_t>(br.index) < snap.pedestriansCrossingPerBranch.size() &&
                             snap.pedestriansCrossingPerBranch[static_cast<std::size_t>(br.index)] > 0;
        const Color bandColor = pedBusy ? Palette::kCrosswalkPedGreen : Palette::kCrosswalkPedRed;
        const Vec2 bandA{br.crosswalkCenter.x - br.tangent.x * hw, br.crosswalkCenter.y - br.tangent.y * hw};
        const Vec2 bandB{br.crosswalkCenter.x + br.tangent.x * hw, br.crosswalkCenter.y + br.tangent.y * hw};
        drawOrientedQuad(sdl, bandA, bandB, 2.0f, bandColor);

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

        // Entrée inhibée par une urgence : hachures rouges sur la voie entrante
        if (static_cast<std::size_t>(br.index) < snap.inhibitedBranches.size() &&
            snap.inhibitedBranches[static_cast<std::size_t>(br.index)]) {
            for (float d = stopD + 8.0f; d < stopD + 72.0f; d += 12.0f) {
                const Vec2 hA{c.x + br.dir.x * d - br.tangent.x * (hw * 0.9f),
                              c.y + br.dir.y * d - br.tangent.y * (hw * 0.9f)};
                const Vec2 hB{c.x + br.dir.x * (d + 8.0f) - br.tangent.x * 2.0f,
                              c.y + br.dir.y * (d + 8.0f) - br.tangent.y * 2.0f};
                drawOrientedQuad(sdl, hA, hB, 2.2f, Palette::kInhibitedRed);
            }
        }

        // Feux véhicule (F_j) et piéton (G_j)
        if (static_cast<std::size_t>(br.index) < snap.lights.size()) {
            const auto& light = snap.lights[static_cast<std::size_t>(br.index)];
            Color fCol = Palette::kLightRed;
            if (light.vehicleLight == app::VehicleLightColor::Green) fCol = Palette::kLightGreen;
            else if (light.vehicleLight == app::VehicleLightColor::Orange) fCol = Palette::kLightOrange;

            drawFilledCircle(sdl, br.vehicleLightPos, 7.5f, Palette::kAsphaltDark, 16);
            drawFilledCircle(sdl, br.vehicleLightPos, 5.2f, fCol, 16);

            const bool blinkOn = std::fmod(animClockSeconds * 4.0, 2.0) < 1.0;
            Color gCol = Palette::kLightRed;
            if (light.pedLight == app::PedLightColor::Walk) gCol = Palette::kLightGreen;
            else if (light.pedLight == app::PedLightColor::Flashing) {
                gCol = blinkOn ? Palette::kLightGreen : Palette::kAsphaltDark;
            }
            drawFilledCircle(sdl, br.pedLightPos, 6.5f, Palette::kAsphaltDark, 16);
            drawFilledCircle(sdl, br.pedLightPos, 4.3f, gCol, 16);
        }

        // Étiquette de branche B_j et pastille couleur destination
        const Vec2 lblPos{c.x + br.dir.x * (len - 18.0f) + br.tangent.x * (hw + 16.0f),
                          c.y + br.dir.y * (len - 18.0f) + br.tangent.y * (hw + 16.0f)};
        const Color bCol = Palette::branchDestinationColor(br.index, snap.branchCount);
        drawFilledCircle(sdl, Vec2{lblPos.x - 10.0f, lblPos.y + 6.0f}, 5.0f, bCol, 12);
        text.drawText("B" + std::to_string(br.index),
                      static_cast<int>(lblPos.x), static_cast<int>(lblPos.y),
                      Palette::kTextPrimary, true);
    }
}

void Renderer::drawRingAndIsland(SDL_Renderer* sdl,
                                 const TextRenderer& text,
                                 const RoundaboutLayout& layout,
                                 const app::Snapshot& snap) const {
    const Vec2 c = layout.center();
    const float ir = layout.islandRadius();
    const float orad = layout.ringOuterRadius();

    // Trottoir extérieur et anneau bitume (SDL_RenderGeometry)
    drawAnnulus(sdl, c, ir - 6.0f, orad + 6.0f, Palette::kSidewalk, 72);
    drawAnnulus(sdl, c, ir, orad, Palette::kAsphalt, 72);

    // Ligne de guidage sur l'anneau
    drawAnnulus(sdl, c, layout.ringMidRadius() - 0.8f, layout.ringMidRadius() + 0.8f,
                Color{225, 225, 220, 90}, 64);

    // Îlot central paysager (pelouse, allées géométriques, fontaine, arbres paramétriques)
    drawFilledCircle(sdl, c, ir - 4.0f, Palette::kCurb, 48);
    drawFilledCircle(sdl, c, ir - 8.0f, Palette::kIslandGrass, 48);

    const int n = layout.branchCount();
    const float gardenR = ir - 14.0f;
    for (int j = 0; j < n; ++j) {
        const float a = RoundaboutLayout::branchAngle(j, n) + kPi / static_cast<float>(n);
        const Vec2 dir = RoundaboutLayout::unitDir(a);
        const Vec2 p0{c.x + dir.x * (gardenR * 0.35f), c.y + dir.y * (gardenR * 0.35f)};
        const Vec2 p1{c.x + dir.x * gardenR, c.y + dir.y * gardenR};
        drawOrientedQuad(sdl, p0, p1, 2.2f, Palette::kSidewalk);
        if (gardenR > 30.0f) {
            const float treeA = RoundaboutLayout::branchAngle(j, n);
            const Vec2 tDir = RoundaboutLayout::unitDir(treeA);
            drawTree(sdl, Vec2{c.x + tDir.x * (gardenR * 0.68f), c.y + tDir.y * (gardenR * 0.68f)},
                     std::clamp(gardenR * 0.14f, 5.0f, 11.0f));
        }
    }
    drawFilledCircle(sdl, c, std::clamp(ir * 0.28f, 10.0f, 22.0f), Palette::kFountainRim, 28);
    drawFilledCircle(sdl, c, std::clamp(ir * 0.21f, 7.0f, 16.0f), Palette::kFountainWater, 24);

    // Étiquettes a_k sur chaque arc
    for (int k = 0; k < n; ++k) {
        const Vec2 mp = layout.arcMidpoint(k);
        const int occ = (static_cast<std::size_t>(k) < snap.arcOccupancies.size())
                            ? snap.arcOccupancies[static_cast<std::size_t>(k)]
                            : 0;
        const std::string label = "a" + std::to_string(k) + " (" + std::to_string(occ) + ")";
        text.drawText(label, static_cast<int>(mp.x - 14.0f), static_cast<int>(mp.y - 6.0f),
                      Color{220, 225, 232, 180}, true);
    }
}

void Renderer::drawDeadlockCircuit(SDL_Renderer* sdl,
                                   const RoundaboutLayout& layout,
                                   const app::Snapshot& snap,
                                   double animClockSeconds) const {
    const float pulse = static_cast<float>(0.5 + 0.5 * std::sin(animClockSeconds * 7.0));
    const Color col{
        static_cast<std::uint8_t>(160 + 95 * pulse),
        40,
        40,
        220
    };
    const int n = layout.branchCount();
    for (int k = 0; k < n; ++k) {
        const Vec2 p0 = layout.arcMidpoint(k);
        const Vec2 p1 = layout.arcMidpoint((k + 1) % n);
        drawOrientedQuad(sdl, p0, p1, 2.5f, col);
    }
    (void)snap;
}

void Renderer::drawPedestrians(SDL_Renderer* sdl,
                               const RoundaboutLayout& layout,
                               const app::Snapshot& snap) const {
    const auto& branches = layout.branches();
    for (const auto& br : branches) {
        const auto sj = static_cast<std::size_t>(br.index);
        const int waiting = (sj < snap.pedestriansWaitingPerBranch.size())
                                ? snap.pedestriansWaitingPerBranch[sj]
                                : 0;
        const int crossing = (sj < snap.pedestriansCrossingPerBranch.size())
                                 ? snap.pedestriansCrossingPerBranch[sj]
                                 : 0;

        for (int p = 0; p < std::min(waiting, 8); ++p) {
            const float offset = layout.roadHalfWidth() + 6.0f + static_cast<float>(p % 2) * 7.0f;
            const float along = static_cast<float>(p / 2) * 7.0f - 6.0f;
            const Vec2 pos{br.crosswalkCenter.x - br.tangent.x * offset + br.dir.x * along,
                           br.crosswalkCenter.y - br.tangent.y * offset + br.dir.y * along};
            drawFilledCircle(sdl, pos, 3.6f, Palette::kPedestrianYellow, 10);
        }

        for (int p = 0; p < std::min(crossing, 8); ++p) {
            const float frac = -0.6f + (1.2f * static_cast<float>(p + 1)) /
                                           static_cast<float>(std::min(crossing, 8) + 1);
            const Vec2 pos{br.crosswalkCenter.x + br.tangent.x * (layout.roadHalfWidth() * frac),
                           br.crosswalkCenter.y + br.tangent.y * (layout.roadHalfWidth() * frac)};
            drawFilledCircle(sdl, pos, 4.0f, Palette::kPedestrianYellow, 10);
        }
    }
}

void Renderer::drawVehicles(SDL_Renderer* sdl,
                            const TextRenderer& text,
                            const RoundaboutLayout& layout,
                            const app::Snapshot& snap,
                            double animClockSeconds) const {
    const bool emergencyBlink = std::fmod(animClockSeconds * 5.0, 2.0) < 1.0;
    const float deadlockPulse = static_cast<float>(0.5 + 0.5 * std::sin(animClockSeconds * 8.0));

    for (const auto& v : snap.vehicles) {
        const VehiclePose pose = layout.vehiclePose(v);
        const bool isEmergency = (v.category == app::VehicleKindView::Emergency);

        // Halo clignotant pour urgence
        if (isEmergency && emergencyBlink) {
            drawFilledCircle(sdl, pose.pos, 17.0f, Palette::kEmergencyHalo, 18);
        }

        // Contour d'état (refus de crédit, attente passage/feu, interblocage pulsé, ou liseré urgence)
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
            drawOrientedBox(sdl, pose.pos, pose.angleRad, 12.5f, 7.8f, *outline);
        }

        const Color bodyColor = isEmergency ? Palette::kVehicleEmergency : Palette::kVehicleNormal;
        drawOrientedBox(sdl, pose.pos, pose.angleRad, 10.0f, 5.6f, bodyColor);

        // Pare-brise avant
        const Vec2 front{pose.pos.x + std::cos(pose.angleRad) * 4.0f,
                         pose.pos.y + std::sin(pose.angleRad) * 4.0f};
        drawOrientedBox(sdl, front, pose.angleRad, 2.4f, 4.0f, Color{210, 232, 248, 220});

        // Pastille destination + identifiant au-dessus
        const Color destColor = Palette::branchDestinationColor(v.destination, snap.branchCount);
        drawFilledCircle(sdl, Vec2{pose.pos.x + 11.0f, pose.pos.y - 12.0f}, 4.0f, destColor, 12);
        const std::string tag = (isEmergency ? "E" : "V") + std::to_string(v.id);
        text.drawText(tag, static_cast<int>(pose.pos.x - 10.0f), static_cast<int>(pose.pos.y - 20.0f),
                      Palette::kTextPrimary, true);
    }
}

} // namespace ui
