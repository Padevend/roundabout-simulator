#pragma once

#include "Commands.hpp"

#include <memory>

namespace domain {
class Simulation;
}

namespace app {

class SimulationRepository;

// Seul point d'entrée de l'UI pour piloter le domaine.
class SimulationController {
public:
    SimulationController(domain::Simulation& simulation, SimulationRepository& repository);
    ~SimulationController();

    SimulationController(const SimulationController&) = delete;
    SimulationController& operator=(const SimulationController&) = delete;

    void handle(const Command& command);
    void update(double realDt);
    void publishNow();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace app
