#pragma once

#include "Palette.hpp"
#include "RoundaboutLayout.hpp"
#include "Snapshot.hpp"
#include "Widgets.hpp"

#include <SDL2/SDL.h>

namespace ui {

// Rendu SDL2 paramétrique en n de la scène du rond-point.
class Renderer {
public:
    void renderScene(SDL_Renderer* sdl,
                     const TextRenderer& text,
                     const RoundaboutLayout& layout,
                     const app::Snapshot& snap,
                     double animClockSeconds) const;

private:
    void drawBackgroundAndTrees(SDL_Renderer* sdl,
                                const RoundaboutLayout& layout) const;
    void drawBranches(SDL_Renderer* sdl,
                      const TextRenderer& text,
                      const RoundaboutLayout& layout,
                      const app::Snapshot& snap,
                      double animClockSeconds) const;
    void drawRingAndIsland(SDL_Renderer* sdl,
                           const TextRenderer& text,
                           const RoundaboutLayout& layout,
                           const app::Snapshot& snap) const;
    void drawDeadlockCircuit(SDL_Renderer* sdl,
                             const RoundaboutLayout& layout,
                             const app::Snapshot& snap,
                             double animClockSeconds) const;
    void drawPedestrians(SDL_Renderer* sdl,
                         const RoundaboutLayout& layout,
                         const app::Snapshot& snap) const;
    void drawVehicles(SDL_Renderer* sdl,
                      const TextRenderer& text,
                      const RoundaboutLayout& layout,
                      const app::Snapshot& snap,
                      double animClockSeconds) const;
};

} // namespace ui
