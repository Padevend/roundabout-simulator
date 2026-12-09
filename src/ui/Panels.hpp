#pragma once

#include "Commands.hpp"
#include "Snapshot.hpp"
#include "Widgets.hpp"

#include <SDL2/SDL.h>
#include <optional>
#include <vector>

namespace ui {

// Panneau latéral gauche flottant (overlay verre dépoli sombre).
class Panels {
public:
    enum class Tab { Global, Journal };

    static constexpr int kMargin = 16;
    static constexpr int kPanelWidth = 368;

    int reservedLeftWidth() const noexcept { return kMargin + kPanelWidth + 14; }

    void layout(int windowHeight, const app::Snapshot& snap);
    void updateHover(int mouseX, int mouseY);
    void handleScroll(int wheelY, const app::Snapshot& snap);
    void draw(SDL_Renderer* sdl, const TextRenderer& text, const app::Snapshot& snap) const;
    std::optional<app::Command> handleClick(int mouseX, int mouseY, const app::Snapshot& snap);

private:
    void drawHeader(SDL_Renderer* sdl, const TextRenderer& text, const app::Snapshot& snap) const;
    void drawGlobalTab(SDL_Renderer* sdl, const TextRenderer& text, const app::Snapshot& snap) const;
    void drawJournalTab(SDL_Renderer* sdl, const TextRenderer& text, const app::Snapshot& snap) const;

    Tab activeTab_ = Tab::Global;
    int windowHeight_ = 900;
    int selectedBranch_ = 0;
    int journalScrollLines_ = 0;

    SDL_Rect frameRect_{0, 0, 0, 0};
    SDL_Rect tabBarRect_{0, 0, 0, 0};
    ButtonWidget tabGlobalBtn_;
    ButtonWidget tabJournalBtn_;

    // Section 1 : Contrôles
    SDL_Rect controlsCard_{0, 0, 0, 0};
    ButtonWidget btnPlayPause_;
    ButtonWidget btnStep_;
    ButtonWidget btnReset_;

    // Section 2 : Paramètres & trafic
    SDL_Rect paramsCard_{0, 0, 0, 0};
    StepperWidget stepBranches_;
    StepperWidget stepCapacity_;
    StepperWidget stepSpeed_;
    ToggleGroupWidget togglePolicy_;
    ButtonWidget btnAddVehicle_;
    ButtonWidget btnAddRandom_;
    ButtonWidget btnAddPeds_;
    ButtonWidget btnAmbulance_;
    ButtonWidget btnFire_;
    ButtonWidget btnPolice_;

    // Section 3 : Scénarios
    SDL_Rect scenariosCard_{0, 0, 0, 0};
    ToggleGroupWidget toggleScenario_;

    // Section 4 : Informations & invariants
    SDL_Rect infoCard_{0, 0, 0, 0};

    // Section 5 : Légende
    SDL_Rect legendCard_{0, 0, 0, 0};

    // Onglet Journal
    SDL_Rect journalCard_{0, 0, 0, 0};
};

} // namespace ui
