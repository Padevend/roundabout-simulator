#pragma once
#include "Snapshot.hpp"

namespace app {

class SimulationRepository {
public:
    const Snapshot& latest() const noexcept { return current_; }
    void publish(Snapshot snapshot);

private:
    Snapshot current_;
};

} // namespace app
