#include "RoundaboutLayout.hpp"

#include <algorithm>
#include <cmath>

namespace ui {

namespace {

constexpr float kPi = 3.14159265358979323846f;

} // namespace

float RoundaboutLayout::branchAngle(int branch, int branchCount) noexcept {
    const int n = std::max(3, branchCount);
    return (kPi * 0.5f) + (2.0f * kPi * static_cast<float>(branch)) / static_cast<float>(n);
}

Vec2 RoundaboutLayout::unitDir(float angleRad) noexcept {
    // Y écran vers le bas : (cos(theta), -sin(theta)) place B0 au Nord (0, -1).
    return Vec2{std::cos(angleRad), -std::sin(angleRad)};
}

void RoundaboutLayout::compute(int branchCount, float canvasWidth, float canvasHeight) {
    branchCount_ = std::max(3, branchCount);
    center_ = Vec2{canvasWidth * 0.5f, canvasHeight * 0.5f};

    const float minDim = std::max(200.0f, std::min(canvasWidth, canvasHeight));
    // Le rayon grandit avec n pour garder chaque arc lisible, tout en tenant dans le cadre.
    const float desiredCircumference = static_cast<float>(branchCount_) * 56.0f;
    const float desiredRingMid = desiredCircumference / (2.0f * kPi);
    const float maxRingMid = minDim * 0.29f;
    ringMidRadius_ = std::clamp(desiredRingMid, minDim * 0.14f, maxRingMid);

    const float ringWidth = std::clamp(minDim * 0.065f - static_cast<float>(branchCount_) * 1.1f, 24.0f, 48.0f);
    islandRadius_ = ringMidRadius_ - ringWidth * 0.5f;
    ringOuterRadius_ = ringMidRadius_ + ringWidth * 0.5f;

    // Largeur des branches réduite légèrement quand n augmente pour éviter tout chevauchement.
    const float maxChordHalf = ringOuterRadius_ * std::sin(kPi / static_cast<float>(branchCount_)) * 0.62f;
    roadHalfWidth_ = std::clamp(ringWidth * 0.85f, 16.0f, std::max(16.0f, maxChordHalf));
    laneOffset_ = roadHalfWidth_ * 0.48f;
    crosswalkWidth_ = std::clamp(ringWidth * 0.45f, 12.0f, 20.0f);
    crosswalkDist_ = ringOuterRadius_ + std::max(28.0f, roadHalfWidth_ * 1.15f);
    branchLength_ = minDim * 0.48f;

    branches_.clear();
    branches_.reserve(static_cast<std::size_t>(branchCount_));

    for (int j = 0; j < branchCount_; ++j) {
        const float angle = branchAngle(j, branchCount_);
        const Vec2 dir = unitDir(angle);
        // Sens antihoraire croissant : tangente = (-dir.y, dir.x) en y-bas = gauche de dir ;
        // la voie entrante (circulation à droite) est à droite en regardant vers le rond-point.
        // En regardant vers l'extérieur (dir), la droite est (-dir.y, dir.x) ?
        // Vérification pour B0 Nord (0, -1) : (-dir.y, dir.x) = (1, 0) = Est (droite de l'écran).
        // Un véhicule allant vers le Sud (vers le centre) roule à sa droite = Ouest (-1, 0) = -tangent !
        const Vec2 rightOut{-dir.y, dir.x};

        BranchGeometry g;
        g.index = j;
        g.angleRad = angle;
        g.dir = dir;
        g.tangent = rightOut;

        const float stopDist = crosswalkDist_ + crosswalkWidth_ * 0.6f + 8.0f;
        // Voie entrante à gauche quand on regarde vers l'extérieur (donc à droite en entrant).
        g.entryLaneCenter = Vec2{center_.x + dir.x * stopDist - rightOut.x * laneOffset_,
                                 center_.y + dir.y * stopDist - rightOut.y * laneOffset_};
        // Voie sortante à droite quand on regarde vers l'extérieur.
        g.exitLaneCenter = Vec2{center_.x + dir.x * stopDist + rightOut.x * laneOffset_,
                                center_.y + dir.y * stopDist + rightOut.y * laneOffset_};
        g.crosswalkCenter = Vec2{center_.x + dir.x * crosswalkDist_,
                                 center_.y + dir.y * crosswalkDist_};
        g.stopLineStart = Vec2{center_.x + dir.x * stopDist - rightOut.x * roadHalfWidth_,
                               center_.y + dir.y * stopDist - rightOut.y * roadHalfWidth_};
        g.stopLineEnd = Vec2{center_.x + dir.x * stopDist,
                             center_.y + dir.y * stopDist};

        const float lightOffset = roadHalfWidth_ + 13.0f;
        g.vehicleLightPos = Vec2{center_.x + dir.x * (stopDist + 6.0f) - rightOut.x * lightOffset,
                                 center_.y + dir.y * (stopDist + 6.0f) - rightOut.y * lightOffset};
        g.pedLightPos = Vec2{center_.x + dir.x * crosswalkDist_ + rightOut.x * lightOffset,
                             center_.y + dir.y * crosswalkDist_ + rightOut.y * lightOffset};

        const float triBase = ringOuterRadius_ + 4.0f;
        const float triTip = crosswalkDist_ - crosswalkWidth_ * 0.7f;
        const float triHalf = std::max(4.0f, roadHalfWidth_ * 0.22f);
        g.splitterTip = Vec2{center_.x + dir.x * triTip, center_.y + dir.y * triTip};
        g.splitterLeft = Vec2{center_.x + dir.x * triBase - rightOut.x * triHalf,
                              center_.y + dir.y * triBase - rightOut.y * triHalf};
        g.splitterRight = Vec2{center_.x + dir.x * triBase + rightOut.x * triHalf,
                               center_.y + dir.y * triBase + rightOut.y * triHalf};

        branches_.push_back(g);
    }
}

VehiclePose RoundaboutLayout::vehiclePose(const app::VehicleView& v) const {
    const int idx = ((v.locationIndex % branchCount_) + branchCount_) % branchCount_;
    const auto& br = branches_[static_cast<std::size_t>(idx)];
    const float p = static_cast<float>(std::clamp(v.progress, 0.0, 1.0));

    if (v.phase == app::VehiclePhaseView::Approaching) {
        const float startD = branchLength_ + 20.0f;
        const float endD = crosswalkDist_ + crosswalkWidth_ + 18.0f;
        const float d = startD + (endD - startD) * p;
        return VehiclePose{
            Vec2{center_.x + br.dir.x * d - br.tangent.x * laneOffset_,
                 center_.y + br.dir.y * d - br.tangent.y * laneOffset_},
            std::atan2(-br.dir.y, -br.dir.x)
        };
    }

    if (v.phase == app::VehiclePhaseView::Queued) {
        const float baseD = crosswalkDist_ + crosswalkWidth_ * 0.7f + 16.0f;
        const float d = std::min(branchLength_ - 10.0f, baseD + static_cast<float>(v.queueRank) * 22.0f);
        return VehiclePose{
            Vec2{center_.x + br.dir.x * d - br.tangent.x * laneOffset_,
                 center_.y + br.dir.y * d - br.tangent.y * laneOffset_},
            std::atan2(-br.dir.y, -br.dir.x)
        };
    }

    if (v.phase == app::VehiclePhaseView::CrossingEntry) {
        const float startD = crosswalkDist_ + crosswalkWidth_ * 0.6f;
        const float endD = ringMidRadius_;
        const float d = startD + (endD - startD) * p;
        const float lateral = laneOffset_ * (1.0f - p * 0.7f);
        return VehiclePose{
            Vec2{center_.x + br.dir.x * d - br.tangent.x * lateral,
                 center_.y + br.dir.y * d - br.tangent.y * lateral},
            std::atan2(-br.dir.y, -br.dir.x)
        };
    }

    if (v.phase == app::VehiclePhaseView::OnRing) {
        const float a0 = branchAngle(idx, branchCount_);
        const float step = (2.0f * kPi) / static_cast<float>(branchCount_);
        const float a = a0 + step * p;
        const Vec2 rad = unitDir(a);
        // Tangente antihoraire en coordonnées écran (y vers le bas).
        const Vec2 ccwTan{-std::sin(a), -std::cos(a)};
        return VehiclePose{
            Vec2{center_.x + rad.x * ringMidRadius_, center_.y + rad.y * ringMidRadius_},
            std::atan2(ccwTan.y, ccwTan.x)
        };
    }

    if (v.phase == app::VehiclePhaseView::ExitStorage) {
        const float d = (ringOuterRadius_ + crosswalkDist_ - crosswalkWidth_ * 0.6f) * 0.5f;
        return VehiclePose{
            Vec2{center_.x + br.dir.x * d + br.tangent.x * laneOffset_,
                 center_.y + br.dir.y * d + br.tangent.y * laneOffset_},
            std::atan2(br.dir.y, br.dir.x)
        };
    }

    // CrossingExit
    const float startD = crosswalkDist_ - crosswalkWidth_ * 0.6f;
    const float endD = crosswalkDist_ + crosswalkWidth_ * 0.9f;
    const float d = startD + (endD - startD) * p;
    return VehiclePose{
        Vec2{center_.x + br.dir.x * d + br.tangent.x * laneOffset_,
             center_.y + br.dir.y * d + br.tangent.y * laneOffset_},
        std::atan2(br.dir.y, br.dir.x)
    };
}

Vec2 RoundaboutLayout::arcMidpoint(int arcIndex) const {
    const float a0 = branchAngle(arcIndex, branchCount_);
    const float step = (2.0f * kPi) / static_cast<float>(branchCount_);
    const Vec2 dir = unitDir(a0 + step * 0.5f);
    return Vec2{center_.x + dir.x * ringMidRadius_, center_.y + dir.y * ringMidRadius_};
}

} // namespace ui
