#pragma once

#include "Palette.hpp"
#include "RoundaboutLayout.hpp"
#include "Snapshot.hpp"
#include "Widgets.hpp"

#include <SDL2/SDL.h>
#include <unordered_map>
#include <vector>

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
    struct PedWalker {
        float progress = 0.0f;    // Position 0..1 sur la traversée
        float direction = 1.0f;   // +1 ou -1 selon le trottoir de départ
        float speed = 0.22f;      // Vitesse normalisée (cycles/s)
        float laneOffset = 0.0f;  // Décalage le long de la largeur du passage
        float stepPhase = 0.0f;   // Phase d'oscillation des bras/pas
    };

    struct PedBranchAnim {
        int lastCrossingCount = 0;
        std::vector<PedWalker> walkers;
    };

    void ensureProceduralTextures(SDL_Renderer* sdl) const;
    void ensureStaticScene(SDL_Renderer* sdl,
                           const RoundaboutLayout& layout) const;
    void updatePedestrianAnims(const app::Snapshot& snap, double simDt) const;
    void drawDynamicOverlay(SDL_Renderer* sdl,
                            const TextRenderer& text,
                            const RoundaboutLayout& layout,
                            const app::Snapshot& snap,
                            double animClockSeconds) const;
    void drawTrafficLights(SDL_Renderer* sdl,
                           const BranchGeometry& br,
                           const app::BranchLightView& light,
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
    mutable std::vector<PedBranchAnim> pedAnims_;
    mutable double lastSimTime_ = -1.0;
};

} // namespace ui
