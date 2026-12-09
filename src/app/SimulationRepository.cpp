#include "SimulationRepository.hpp"
#include <utility>

namespace app {

void SimulationRepository::publish(Snapshot snapshot) {
    current_ = std::move(snapshot);
}

} // namespace app
