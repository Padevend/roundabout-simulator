#include "Simulation.hpp"
#include "SimulationRepository.hpp"
#include "SimulationController.hpp"
#include "Application.hpp"

int main() {
    domain::Simulation simulation;
    app::SimulationRepository repository;
    app::SimulationController controller(simulation, repository);
    ui::Application application(controller, repository);
    return application.run();
}
