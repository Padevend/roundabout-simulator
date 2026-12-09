#include "RoundaboutLayout.hpp"

#include <algorithm>
#include <cmath>

namespace ui {

namespace {

constexpr float kPi = 3.14159265358979323846f;

Vec2 evalCubicBezier(Vec2 p0, Vec2 p1, Vec2 p2, Vec2 p3, float t) {
    const float u = 1.0f - t;
    const float uu = u * u;
    const float tt = t * t;
    const float w0 = uu * u;
    const float w1 = 3.0f * uu * t;
    const float w2 = 3.0f * u * tt;
    const float w3 = tt * t;
    return Vec2{
        w0 * p0.x + w1 * p1.x + w2 * p2.x + w3 * p3.x,
        w0 * p0.y + w1 * p1.y + w2 * p2.y + w3 * p3.y
    };
}

Vec2 evalCubicBezierTangent(Vec2 p0, Vec2 p1, Vec2 p2, Vec2 p3, float t) {
    const float u = 1.0f - t;
    const float a = 3.0f * u * u;
    const float b = 6.0f * u * t;
    const float c = 3.0f * t * t;
    return Vec2{
        a * (p1.x - p0.x) + b * (p2.x - p1.x) + c * (p3.x - p2.x),
        a * (p1.y - p0.y) + b * (p2.y - p1.y) + c * (p3.y - p2.y)
    };
}

} // namespace

float RoundaboutLayout::branchAngle(int branch, int branchCount) noexcept {
    const int n = std::max(3, branchCount);
    return (kPi * 0.5f) + (2.0f * kPi * static_cast<float>(branch)) / static_cast<float>(n);
}

Vec2 RoundaboutLayout::unitDir(float angleRad) noexcept {
    return Vec2{std::cos(angleRad), -std::sin(angleRad)};
}

void RoundaboutLayout::compute(int branchCount,
                               float windowWidth,
                               float windowHeight,
                               float leftOverlayReservedWidth) {
    branchCount_ = std::max(3, branchCount);
    windowWidth_ = std::max(400.0f, windowWidth);
    windowHeight_ = std::max(300.0f, windowHeight);

    const float usableW = std::max(320.0f, windowWidth_ - leftOverlayReservedWidth);
    center_ = Vec2{leftOverlayReservedWidth + usableW * 0.5f, windowHeight_ * 0.5f};

    const float minDim = std::max(260.0f, std::min(usableW, windowHeight_));
    const float desiredCircumference = static_cast<float>(branchCount_) * 62.0f;
    const float desiredRingMid = desiredCircumference / (2.0f * kPi);
    ringMidRadius_ = std::clamp(desiredRingMid, minDim * 0.16f, minDim * 0.27f);

    const float ringWidth = std::clamp(minDim * 0.068f - static_cast<float>(branchCount_) * 1.1f, 26.0f, 48.0f);
    islandRadius_ = ringMidRadius_ - ringWidth * 0.5f;
    ringOuterRadius_ = ringMidRadius_ + ringWidth * 0.5f;

    const float maxChordHalf = ringOuterRadius_ * std::sin(kPi / static_cast<float>(branchCount_)) * 0.62f;
    roadHalfWidth_ = std::clamp(ringWidth * 0.85f, 17.0f, std::max(17.0f, maxChordHalf));
    laneOffset_ = roadHalfWidth_ * 0.48f;
    crosswalkWidth_ = std::clamp(ringWidth * 0.45f, 13.0f, 20.0f);
    crosswalkDist_ = ringOuterRadius_ + std::max(30.0f, roadHalfWidth_ * 1.15f);

    // Routes longues : dépassent toujours le bord de la fenêtre quelle que soit l'orientation.
    branchLength_ = std::hypot(windowWidth_, windowHeight_) + 120.0f;

    branches_.clear();
    branches_.reserve(static_cast<std::size_t>(branchCount_));

    for (int j = 0; j < branchCount_; ++j) {
        const float angle = branchAngle(j, branchCount_);
        const Vec2 dir = unitDir(angle);
        const Vec2 rightOut{-dir.y, dir.x};

        BranchGeometry g;
        g.index = j;
        g.angleRad = angle;
        g.dir = dir;
        g.tangent = rightOut;

        const float stopDist = crosswalkDist_ + crosswalkWidth_ * 0.6f + 8.0f;
        g.entryLaneCenter = Vec2{center_.x + dir.x * stopDist - rightOut.x * laneOffset_,
                                 center_.y + dir.y * stopDist - rightOut.y * laneOffset_};
        g.exitLaneCenter = Vec2{center_.x + dir.x * stopDist + rightOut.x * laneOffset_,
                                center_.y + dir.y * stopDist + rightOut.y * laneOffset_};
        g.crosswalkCenter = Vec2{center_.x + dir.x * crosswalkDist_,
                                 center_.y + dir.y * crosswalkDist_};
        g.stopLineStart = Vec2{center_.x + dir.x * stopDist - rightOut.x * roadHalfWidth_,
                               center_.y + dir.y * stopDist - rightOut.y * roadHalfWidth_};
        g.stopLineEnd = Vec2{center_.x + dir.x * stopDist,
                             center_.y + dir.y * stopDist};

        const float lightOffset = roadHalfWidth_ + 14.0f;
        g.vehicleLightPos = Vec2{center_.x + dir.x * (stopDist + 6.0f) - rightOut.x * lightOffset,
                                 center_.y + dir.y * (stopDist + 6.0f) - rightOut.y * lightOffset};
        g.pedLightPos = Vec2{center_.x + dir.x * crosswalkDist_ + rightOut.x * lightOffset,
                             center_.y + dir.y * crosswalkDist_ + rightOut.y * lightOffset};

        const float triBase = ringOuterRadius_ + 4.0f;
        const float triTip = crosswalkDist_ - crosswalkWidth_ * 0.72f;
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
    const float step = (2.0f * kPi) / static_cast<float>(branchCount_);

    if (v.phase == app::VehiclePhaseView::Approaching) {
        const float startD = crosswalkDist_ + 220.0f;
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
        const float d = baseD + static_cast<float>(v.queueRank) * 24.0f;
        return VehiclePose{
            Vec2{center_.x + br.dir.x * d - br.tangent.x * laneOffset_,
                 center_.y + br.dir.y * d - br.tangent.y * laneOffset_},
            std::atan2(-br.dir.y, -br.dir.x)
        };
    }

    if (v.phase == app::VehiclePhaseView::CrossingEntry) {
        // Courbe de Bézier cubique du point d'arrêt vers la tangente de l'anneau.
        const float stopDist = crosswalkDist_ + crosswalkWidth_ * 0.6f + 8.0f;
        const Vec2 p0{center_.x + br.dir.x * stopDist - br.tangent.x * laneOffset_,
                      center_.y + br.dir.y * stopDist - br.tangent.y * laneOffset_};
        const Vec2 p1{center_.x + br.dir.x * crosswalkDist_ - br.tangent.x * laneOffset_,
                      center_.y + br.dir.y * crosswalkDist_ - br.tangent.y * laneOffset_};
        const float aEnd = br.angleRad + step * 0.06f;
        const Vec2 radEnd = unitDir(aEnd);
        const Vec2 p3{center_.x + radEnd.x * ringMidRadius_, center_.y + radEnd.y * ringMidRadius_};
        const Vec2 p2{center_.x + br.dir.x * (ringOuterRadius_ + 10.0f) - br.tangent.x * (laneOffset_ * 0.4f),
                      center_.y + br.dir.y * (ringOuterRadius_ + 10.0f) - br.tangent.y * (laneOffset_ * 0.4f)};

        const Vec2 pos = evalCubicBezier(p0, p1, p2, p3, p);
        const Vec2 tan = evalCubicBezierTangent(p0, p1, p2, p3, p);
        return VehiclePose{pos, std::atan2(tan.y, tan.x)};
    }

    if (v.phase == app::VehiclePhaseView::OnRing) {
        const float a = br.angleRad + step * (0.06f + 0.94f * p);
        const Vec2 rad = unitDir(a);
        const Vec2 ccwTan{-std::sin(a), -std::cos(a)};
        return VehiclePose{
            Vec2{center_.x + rad.x * ringMidRadius_, center_.y + rad.y * ringMidRadius_},
            std::atan2(ccwTan.y, ccwTan.x)
        };
    }

    if (v.phase == app::VehiclePhaseView::ExitStorage) {
        const float d = (ringOuterRadius_ + crosswalkDist_ - crosswalkWidth_ * 0.65f) * 0.5f;
        return VehiclePose{
            Vec2{center_.x + br.dir.x * d + br.tangent.x * laneOffset_,
                 center_.y + br.dir.y * d + br.tangent.y * laneOffset_},
            std::atan2(br.dir.y, br.dir.x)
        };
    }

    // CrossingExit : traverse le passage piéton puis accélère sur la voie sortante.
    const float startD = (ringOuterRadius_ + crosswalkDist_ - crosswalkWidth_ * 0.65f) * 0.5f;
    const float endD = crosswalkDist_ + crosswalkWidth_ + 55.0f;
    const float ease = p * p * (3.0f - 2.0f * p);
    const float d = startD + (endD - startD) * ease;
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
