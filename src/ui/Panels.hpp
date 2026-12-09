#pragma once

#include "Commands.hpp"
#include "Snapshot.hpp"
#include "Widgets.hpp"

#include <SDL2/SDL.h>
#include <optional>
#include <vector>

namespace ui {

// Panneaux latéraux : contrôles, état/invariants, métriques, légende et journal.
class Panels {
public:
    void layout(int panelX, int panelWidth, int windowHeight, const app::Snapshot& snap);
    void draw(SDL_Renderer* sdl, const TextRenderer& text, const app::Snapshot& snap) const;
    std::optional<app::Command> handleClick(int mouseX, int mouseY, const app::Snapshot& snap);

private:
    int panelX_ = 0;
    int panelWidth_ = 380;
    int windowHeight_ = 900;
    int selectedBranch_ = 0;

    ButtonWidget btnPlayPause_;
    ButtonWidget btnStep_;
    ButtonWidget btnReset_;
    StepperWidget stepBranches_;
    StepperWidget stepCapacity_;
    StepperWidget stepSpeed_;
    ToggleGroupWidget togglePolicy_;
    ToggleGroupWidget toggleScenario_;
    ButtonWidget btnAddVehicle_;
    ButtonWidget btnAddRandom_;
    ButtonWidget btnAddPeds_;
    ButtonWidget btnAmbulance_;
    ButtonWidget btnFire_;
    ButtonWidget btnPolice_;

    SDL_Rect statusCard_{0, 0, 0, 0};
    SDL_Rect legendCard_{0, 0, 0, 0};
    SDL_Rect logCard_{0, 0, 0, 0};
};

} // namespace ui
