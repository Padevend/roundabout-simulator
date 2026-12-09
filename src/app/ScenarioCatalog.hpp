#pragma once

#include "Commands.hpp"

#include <vector>

namespace domain {
class Simulation;
}

namespace app {

struct ScheduledEvent {
    double triggerTime = 0.0;
    Command action;
};

struct ScenarioPlan {
    ScenarioId id = ScenarioId::A;
    int branchCount = 3;
    int arcCapacity = 1;
    int exitCapacity = 1;
    PolicyType policy = PolicyType::CreditRegulation;
    double fastForwardTo = 0.0;
    std::vector<ScheduledEvent> events;
};

// Catalogue des scénarios A, B, C issus du §10 du document de référence.
class ScenarioCatalog {
public:
    static ScenarioPlan build(ScenarioId id);
    static void applyInitialSetup(const ScenarioPlan& plan, domain::Simulation& sim);
};

} // namespace app
