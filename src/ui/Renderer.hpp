#pragma once

#include "Palette.hpp"
#include "RoundaboutLayout.hpp"
#include "Snapshot.hpp"
#include "Widgets.hpp"

#include <SDL2/SDL.h>
#include <unordered_map>

namespace ui {

// Rendu SDL2 paramétrique en n avec textures procédurales et cache hors-écran.
class Renderer {
public:
    Renderer() = default;
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void renderScene(SDL_Renderer* sdl,
                     const TextRenderer& text,
                     const RoundaboutLayout& layout,
                     const app::Snapshot& snap,
                     double animClockSeconds,
                     double frameDtSeconds) const;

    void releaseTextures() const;

private:
    void ensureProceduralTextures(SDL_Renderer* sdl) const;
    void ensureStaticScene(SDL_Renderer* sdl,
                           const RoundaboutLayout& layout) const;
    void drawDynamicOverlay(SDL_Renderer* sdl,
                            const TextRenderer& text,
                            const RoundaboutLayout& layout,
                            const app::Snapshot& snap,
                            double animClockSeconds) const;
    void drawDeadlockCircuit(SDL_Renderer* sdl,
                             const RoundaboutLayout& layout,
                             double animClockSeconds) const;
    void drawPedestrians(SDL_Renderer* sdl,
                         const RoundaboutLayout& layout,
                         const app::Snapshot& snap) const;
    void drawVehicles(SDL_Renderer* sdl,
                      const TextRenderer& text,
                      const RoundaboutLayout& layout,
                      const app::Snapshot& snap,
                      double animClockSeconds,
                      double frameDtSeconds) const;

    VehiclePose smoothPose(int vehicleId, const VehiclePose& target, double dt) const;

    mutable SDL_Texture* texGrass_ = nullptr;
    mutable SDL_Texture* texGrain_ = nullptr;
    mutable SDL_Texture* staticSceneTex_ = nullptr;
    mutable int cachedWidth_ = 0;
    mutable int cachedHeight_ = 0;
    mutable int cachedBranches_ = 0;
    mutable float cachedCenterX_ = -1.0f;

    mutable std::unordered_map<int, VehiclePose> smoothedPoses_;
    mutable double lastSimTime_ = -1.0;
};

} // namespace ui
