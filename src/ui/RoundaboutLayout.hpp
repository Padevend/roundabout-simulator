#pragma once

#include "Snapshot.hpp"

#include <vector>

namespace ui {

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct BranchGeometry {
    int index = 0;
    float angleRad = 0.0f;
    Vec2 dir{0.0f, 0.0f};      // Direction vers l'extérieur (du centre vers la branche)
    Vec2 tangent{0.0f, 0.0f};  // Droite en regardant vers l'extérieur
    Vec2 entryLaneCenter{0.0f, 0.0f};
    Vec2 exitLaneCenter{0.0f, 0.0f};
    Vec2 crosswalkCenter{0.0f, 0.0f};
    Vec2 stopLineStart{0.0f, 0.0f};
    Vec2 stopLineEnd{0.0f, 0.0f};
    Vec2 vehicleLightPos{0.0f, 0.0f};
    Vec2 vehiclePolePos{0.0f, 0.0f};
    Vec2 pedLightPos{0.0f, 0.0f};
    Vec2 pedPolePos{0.0f, 0.0f};
    Vec2 splitterTip{0.0f, 0.0f};
    Vec2 splitterLeft{0.0f, 0.0f};
    Vec2 splitterRight{0.0f, 0.0f};
};

struct VehiclePose {
    Vec2 pos{0.0f, 0.0f};
    float angleRad = 0.0f;
    bool rightSignal = false; // Clignotant droit actif (entrée/sortie de branche)
};

// Géométrie paramétrique en n, couvrant toute la fenêtre avec routes continues.
class RoundaboutLayout {
public:
    void compute(int branchCount,
                 float windowWidth,
                 float windowHeight,
                 float leftOverlayReservedWidth = 0.0f);

    int branchCount() const noexcept { return branchCount_; }
    float windowWidth() const noexcept { return windowWidth_; }
    float windowHeight() const noexcept { return windowHeight_; }
    Vec2 center() const noexcept { return center_; }
    float islandRadius() const noexcept { return islandRadius_; }
    float ringMidRadius() const noexcept { return ringMidRadius_; }
    float ringOuterRadius() const noexcept { return ringOuterRadius_; }
    float roadHalfWidth() const noexcept { return roadHalfWidth_; }
    float crosswalkDist() const noexcept { return crosswalkDist_; }
    float stopDist() const noexcept { return stopDist_; }
    float branchLength() const noexcept { return branchLength_; }
    float crosswalkWidth() const noexcept { return crosswalkWidth_; }
    float laneOffset() const noexcept { return laneOffset_; }

    const std::vector<BranchGeometry>& branches() const noexcept { return branches_; }
    VehiclePose vehiclePose(const app::VehicleView& vehicle) const;
    Vec2 arcMidpoint(int arcIndex) const;

    static float branchAngle(int branch, int branchCount) noexcept;
    static Vec2 unitDir(float angleRad) noexcept;
    static Vec2 ccwTangent(float angleRad) noexcept;

private:
    float entryMergeDelta(float step) const noexcept;
    float exitStartDelta(float step) const noexcept;
    float exitStorageDist() const noexcept;
    float queueFrontDist() const noexcept;

    int branchCount_ = 3;
    float windowWidth_ = 1360.0f;
    float windowHeight_ = 860.0f;
    Vec2 center_{0.0f, 0.0f};
    float islandRadius_ = 70.0f;
    float ringMidRadius_ = 95.0f;
    float ringOuterRadius_ = 120.0f;
    float roadHalfWidth_ = 30.0f;
    float laneOffset_ = 14.0f;
    float crosswalkDist_ = 165.0f;
    float crosswalkWidth_ = 18.0f;
    float stopDist_ = 185.0f;
    float branchLength_ = 1400.0f;
    std::vector<BranchGeometry> branches_;
};

} // namespace ui
