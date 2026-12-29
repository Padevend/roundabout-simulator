#include "RoundaboutLayout.hpp"

#include <algorithm>
#include <cmath>

namespace ui {

namespace {

constexpr float kPi = 3.14159265358979323846f;

Vec2 addVec(Vec2 a, Vec2 b) { return Vec2{a.x + b.x, a.y + b.y}; }
Vec2 subVec(Vec2 a, Vec2 b) { return Vec2{a.x - b.x, a.y - b.y}; }
Vec2 scaleVec(Vec2 v, float s) { return Vec2{v.x * s, v.y * s}; }
Vec2 lerpVec(Vec2 a, Vec2 b, float t) {
    return Vec2{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
}
float vecLen(Vec2 v) { return std::hypot(v.x, v.y); }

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

// Résout l'intersection des rayons p0 + s*d0 et p3 + u*d1 pour un virage C1 sans point d'inflexion.
Vec2 buildFilletControlIntersection(Vec2 p0, Vec2 t0, Vec2 p3, Vec2 t3, float fallbackFrac) {
    const Vec2 d0 = t0;
    const Vec2 d1{-t3.x, -t3.y};
    const Vec2 dp = subVec(p3, p0);
    const float det = d1.x * d0.y - d0.x * d1.y;
    if (std::abs(det) > 1e-4f) {
        const float s = (d1.x * dp.y - dp.x * d1.y) / det;
        const float u = (d0.x * dp.y - d0.y * dp.x) / det;
        const float maxDist = vecLen(dp) * 1.15f;
        if (s > 1.0f && u > 1.0f && s < maxDist && u < maxDist) {
            return addVec(p0, scaleVec(d0, s));
        }
    }
    return lerpVec(p0, p3, fallbackFrac);
}

// Échantillonne une courbe de Bézier cubique en donnant l'angle tangentiel exact.
VehiclePose sampleBezierPose(Vec2 p0, Vec2 t0, Vec2 p3, Vec2 t3,
                             float k0, float k1, float t, bool rightSignal) {
    const Vec2 corner = buildFilletControlIntersection(p0, t0, p3, t3, 0.5f);
    const Vec2 p1 = lerpVec(p0, corner, k0);
    const Vec2 p2 = lerpVec(p3, corner, k1);
    const Vec2 pos = evalCubicBezier(p0, p1, p2, p3, t);
    Vec2 tan = evalCubicBezierTangent(p0, p1, p2, p3, t);
    if (vecLen(tan) < 1e-4f) {
        tan = (t < 0.5f) ? t0 : t3;
    }
    return VehiclePose{pos, std::atan2(tan.y, tan.x), rightSignal};
}

} // namespace

float RoundaboutLayout::branchAngle(int branch, int branchCount) noexcept {
    const int n = std::max(3, branchCount);
    return (kPi * 0.5f) + (2.0f * kPi * static_cast<float>(branch)) / static_cast<float>(n);
}

Vec2 RoundaboutLayout::unitDir(float angleRad) noexcept {
    return Vec2{std::cos(angleRad), -std::sin(angleRad)};
}

Vec2 RoundaboutLayout::ccwTangent(float angleRad) noexcept {
    return Vec2{-std::sin(angleRad), -std::cos(angleRad)};
}

float RoundaboutLayout::entryMergeDelta(float step) const noexcept {
    const float laneArc = std::asin(std::clamp(laneOffset_ / std::max(1.0f, ringMidRadius_), 0.04f, 0.45f));
    return std::min(step * 0.25f, laneArc + std::min(step * 0.14f, 0.19f));
}

float RoundaboutLayout::exitStartDelta(float step) const noexcept {
    const float laneArc = std::asin(std::clamp(laneOffset_ / std::max(1.0f, ringMidRadius_), 0.04f, 0.45f));
    return std::min(step * 0.28f, laneArc + std::min(step * 0.18f, 0.24f));
}

float RoundaboutLayout::exitStorageDist() const noexcept {
    return (ringOuterRadius_ + crosswalkDist_ - crosswalkWidth_ * 0.65f) * 0.5f;
}

float RoundaboutLayout::queueFrontDist() const noexcept {
    return stopDist_ + 13.0f;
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
    crosswalkDist_ = ringOuterRadius_ + std::max(34.0f, roadHalfWidth_ * 1.28f);
    stopDist_ = crosswalkDist_ + crosswalkWidth_ * 0.6f + 8.0f;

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

        g.entryLaneCenter = Vec2{center_.x + dir.x * stopDist_ - rightOut.x * laneOffset_,
                                 center_.y + dir.y * stopDist_ - rightOut.y * laneOffset_};
        g.exitLaneCenter = Vec2{center_.x + dir.x * stopDist_ + rightOut.x * laneOffset_,
                                center_.y + dir.y * stopDist_ + rightOut.y * laneOffset_};
        g.crosswalkCenter = Vec2{center_.x + dir.x * crosswalkDist_,
                                 center_.y + dir.y * crosswalkDist_};
        g.stopLineStart = Vec2{center_.x + dir.x * stopDist_ - rightOut.x * roadHalfWidth_,
                               center_.y + dir.y * stopDist_ - rightOut.y * roadHalfWidth_};
        g.stopLineEnd = Vec2{center_.x + dir.x * stopDist_,
                             center_.y + dir.y * stopDist_};

        // Feu véhicule : sur le trottoir droit de la voie entrante, légèrement en retrait de la ligne d'arrêt.
        const float vehPoleOff = roadHalfWidth_ + 24.0f;
        const float vehLightDist = stopDist_ + 11.0f;
        g.vehiclePolePos = Vec2{center_.x + dir.x * vehLightDist - rightOut.x * vehPoleOff,
                                center_.y + dir.y * vehLightDist - rightOut.y * vehPoleOff};
        g.vehicleLightPos = Vec2{center_.x + dir.x * vehLightDist - rightOut.x * (roadHalfWidth_ + 12.0f),
                                 center_.y + dir.y * vehLightDist - rightOut.y * (roadHalfWidth_ + 12.0f)};

        // Feu piéton : de l'autre côté du passage piéton, bien séparé du feu véhicule.
        const float pedPoleOff = roadHalfWidth_ + 21.0f;
        g.pedPolePos = Vec2{center_.x + dir.x * crosswalkDist_ + rightOut.x * pedPoleOff,
                            center_.y + dir.y * crosswalkDist_ + rightOut.y * pedPoleOff};
        g.pedLightPos = Vec2{center_.x + dir.x * crosswalkDist_ + rightOut.x * (roadHalfWidth_ + 11.5f),
                             center_.y + dir.y * crosswalkDist_ + rightOut.y * (roadHalfWidth_ + 11.5f)};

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
    const int nextIdx = (idx + 1) % branchCount_;
    const auto& br = branches_[static_cast<std::size_t>(idx)];
    const auto& nextBr = branches_[static_cast<std::size_t>(nextIdx)];
    const float p = static_cast<float>(std::clamp(v.progress, 0.0, 1.0));
    const float step = (2.0f * kPi) / static_cast<float>(branchCount_);
    const float qFront = queueFrontDist();

    if (v.phase == app::VehiclePhaseView::Approaching) {
        const float startD = crosswalkDist_ + 220.0f;
        const float d = startD + (qFront - startD) * p;
        return VehiclePose{
            Vec2{center_.x + br.dir.x * d - br.tangent.x * laneOffset_,
                 center_.y + br.dir.y * d - br.tangent.y * laneOffset_},
            std::atan2(-br.dir.y, -br.dir.x),
            false
        };
    }

    if (v.phase == app::VehiclePhaseView::Queued) {
        const float d = qFront + static_cast<float>(v.queueRank) * 25.0f;
        return VehiclePose{
            Vec2{center_.x + br.dir.x * d - br.tangent.x * laneOffset_,
                 center_.y + br.dir.y * d - br.tangent.y * laneOffset_},
            std::atan2(-br.dir.y, -br.dir.x),
            false
        };
    }

    if (v.phase == app::VehiclePhaseView::CrossingEntry) {
        // Virage C1 continu : part droit dans la voie entrante et s'aligne exactement sur l'anneau.
        const Vec2 p0{center_.x + br.dir.x * qFront - br.tangent.x * laneOffset_,
                      center_.y + br.dir.y * qFront - br.tangent.y * laneOffset_};
        const Vec2 t0{-br.dir.x, -br.dir.y};
        const float aEnd = br.angleRad + entryMergeDelta(step);
        const Vec2 p3 = addVec(center_, scaleVec(unitDir(aEnd), ringMidRadius_));
        const Vec2 t3 = ccwTangent(aEnd);
        return sampleBezierPose(p0, t0, p3, t3, 0.58f, 0.78f, p, true);
    }

    if (v.phase == app::VehiclePhaseView::OnRing) {
        const float aStart = br.angleRad + ((v.origin == idx) ? entryMergeDelta(step) : 0.0f);
        const float aNext = br.angleRad + step;
        const bool exitingNext = (v.destination == nextIdx);

        if (!exitingNext) {
            const float a = aStart + (aNext - aStart) * p;
            const Vec2 rad = unitDir(a);
            const Vec2 tan = ccwTangent(a);
            return VehiclePose{
                addVec(center_, scaleVec(rad, ringMidRadius_)),
                std::atan2(tan.y, tan.x),
                false
            };
        }

        // Portion circulaire suivie d'un virage de sortie C1 vers la voie sortante (sans dépassement).
        const float aExitStart = std::max(aStart + 0.01f, aNext - exitStartDelta(step));
        const Vec2 exitStartPos = addVec(center_, scaleVec(unitDir(aExitStart), ringMidRadius_));
        const Vec2 exitStartTan = ccwTangent(aExitStart);
        const float sDist = exitStorageDist();
        const Vec2 exitEndPos{center_.x + nextBr.dir.x * sDist + nextBr.tangent.x * laneOffset_,
                              center_.y + nextBr.dir.y * sDist + nextBr.tangent.y * laneOffset_};
        const Vec2 exitEndTan = nextBr.dir;

        const float arcLen = std::max(1.0f, ringMidRadius_ * (aExitStart - aStart));
        const float exitLen = std::max(1.0f, vecLen(subVec(exitEndPos, exitStartPos)) * 1.12f);
        const float split = std::clamp(arcLen / (arcLen + exitLen), 0.15f, 0.85f);

        if (p <= split) {
            const float u = p / split;
            const float a = aStart + (aExitStart - aStart) * u;
            const Vec2 rad = unitDir(a);
            const Vec2 tan = ccwTangent(a);
            return VehiclePose{
                addVec(center_, scaleVec(rad, ringMidRadius_)),
                std::atan2(tan.y, tan.x),
                u > 0.65f
            };
        }
        const float u = (p - split) / std::max(1e-4f, 1.0f - split);
        return sampleBezierPose(exitStartPos, exitStartTan, exitEndPos, exitEndTan, 0.72f, 0.70f, u, true);
    }

    if (v.phase == app::VehiclePhaseView::ExitStorage) {
        const float d = exitStorageDist();
        return VehiclePose{
            Vec2{center_.x + br.dir.x * d + br.tangent.x * laneOffset_,
                 center_.y + br.dir.y * d + br.tangent.y * laneOffset_},
            std::atan2(br.dir.y, br.dir.x),
            true
        };
    }

    // CrossingExit : traverse le passage piéton puis accélère naturellement sur la voie sortante.
    const float startD = exitStorageDist();
    const float endD = crosswalkDist_ + crosswalkWidth_ + 62.0f;
    const float ease = p * p * (3.0f - 2.0f * p);
    const float d = startD + (endD - startD) * ease;
    return VehiclePose{
        Vec2{center_.x + br.dir.x * d + br.tangent.x * laneOffset_,
             center_.y + br.dir.y * d + br.tangent.y * laneOffset_},
        std::atan2(br.dir.y, br.dir.x),
        p < 0.35f
    };
}

Vec2 RoundaboutLayout::arcMidpoint(int arcIndex) const {
    const float a0 = branchAngle(arcIndex, branchCount_);
    const float step = (2.0f * kPi) / static_cast<float>(branchCount_);
    const Vec2 dir = unitDir(a0 + step * 0.5f);
    return Vec2{center_.x + dir.x * ringMidRadius_, center_.y + dir.y * ringMidRadius_};
}

} // namespace ui
