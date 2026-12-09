#pragma once

namespace app {
class SimulationController;
class SimulationRepository;
}

namespace ui {

// Boucle principale SDL2/SDL2_ttf (événements, commandes, rendu).
class Application {
public:
    Application(app::SimulationController& controller, const app::SimulationRepository& repository);
    int run();

private:
    app::SimulationController& controller_;
    const app::SimulationRepository& repository_;
};

} // namespace ui
