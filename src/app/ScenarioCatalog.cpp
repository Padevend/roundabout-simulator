#include "ScenarioCatalog.hpp"
#include "Simulation.hpp"

namespace app {

namespace {

// §10 : étude de cas (n branches nominales, K = kappa = 1).
constexpr int kCaseStudyCapacity = domain::RoundaboutConfig::kSimulationCapacity;

domain::AdmissionMode toDomainPolicy(PolicyType policy) {
    switch (policy) {
        case PolicyType::NoRegulation: return domain::AdmissionMode::NoRegulation;
        case PolicyType::CreditRegulation: return domain::AdmissionMode::CreditRegulation;
        case PolicyType::BankerRegulation: return domain::AdmissionMode::BankerRegulation;
    }
    return domain::AdmissionMode::CreditRegulation;
}

} // namespace

ScenarioPlan ScenarioCatalog::build(ScenarioId id) {
    ScenarioPlan plan;
    plan.id = id;
    plan.branchCount = domain::RoundaboutConfig::kNominalBranchCount;
    plan.arcCapacity = kCaseStudyCapacity;
    plan.exitCapacity = kCaseStudyCapacity;

    if (id == ScenarioId::A) {
        plan.policy = PolicyType::NoRegulation;
        plan.events = {
            {0.0, AddVehicle{0, 2}},
            {0.0, AddVehicle{1, 3}},
            {0.0, AddVehicle{2, 0}},
            {0.0, AddVehicle{3, 1}},
        };
        return plan;
    }

    plan.policy = PolicyType::CreditRegulation;
    plan.events = {
        {0.0, AddVehicle{0, 2}},
        {0.5, AddVehicle{3, 1}},
        {1.0, AddVehicle{1, 3}},
        {1.5, AddVehicle{2, 0}},
    };

    if (id == ScenarioId::C) {
        plan.fastForwardTo = 28.0;
        plan.events.push_back({31.0, SpawnEmergency{1, 3, EmergencyType::Ambulance}});
        plan.events.push_back({33.0, AddVehicle{2, 0}});
        plan.events.push_back({33.0, AddPedestrians{3, 2}});
    }
    return plan;
}

void ScenarioCatalog::applyInitialSetup(const ScenarioPlan& plan, domain::Simulation& sim) {
    domain::RoundaboutConfig cfg;
    cfg.branchCount = plan.branchCount;
    cfg.arcCapacity = plan.arcCapacity;
    cfg.exitStorageCapacity = plan.exitCapacity;
    cfg.reservedEmergencyCredits = 1;
    sim.reset(cfg, toDomainPolicy(plan.policy));

    if (plan.id == ScenarioId::B || plan.id == ScenarioId::C) {
        sim.addPedestrians(2, 3);
        sim.setBranchLightPhase(2, domain::LightPhase::PW, 0.0);
    }
}

} // namespace app
