#include "SimulationController.hpp"

#include "ScenarioCatalog.hpp"
#include "Simulation.hpp"
#include "SimulationRepository.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <unordered_map>
#include <vector>

namespace app {

namespace {

constexpr double kMinSpeed = 0.25;
constexpr double kMaxSpeed = 8.0;
constexpr double kMaxFrameDt = 0.1;
constexpr double kEps = 1e-9;

domain::AdmissionMode toDomainPolicy(PolicyType policy) {
    switch (policy) {
        case PolicyType::NoRegulation: return domain::AdmissionMode::NoRegulation;
        case PolicyType::CreditRegulation: return domain::AdmissionMode::CreditRegulation;
        case PolicyType::BankerRegulation: return domain::AdmissionMode::BankerRegulation;
    }
    return domain::AdmissionMode::CreditRegulation;
}

PolicyType fromDomainPolicy(domain::AdmissionMode mode) {
    switch (mode) {
        case domain::AdmissionMode::NoRegulation: return PolicyType::NoRegulation;
        case domain::AdmissionMode::CreditRegulation: return PolicyType::CreditRegulation;
        case domain::AdmissionMode::BankerRegulation: return PolicyType::BankerRegulation;
    }
    return PolicyType::CreditRegulation;
}

domain::EmergencyKind toDomainEmergency(EmergencyType kind) {
    switch (kind) {
        case EmergencyType::Police: return domain::EmergencyKind::Police;
        case EmergencyType::Fire: return domain::EmergencyKind::Fire;
        case EmergencyType::Ambulance: return domain::EmergencyKind::Ambulance;
    }
    return domain::EmergencyKind::Ambulance;
}

EmergencyKindView toEmergencyView(domain::EmergencyKind kind) {
    switch (kind) {
        case domain::EmergencyKind::None: return EmergencyKindView::None;
        case domain::EmergencyKind::Police: return EmergencyKindView::Police;
        case domain::EmergencyKind::Fire: return EmergencyKindView::Fire;
        case domain::EmergencyKind::Ambulance: return EmergencyKindView::Ambulance;
    }
    return EmergencyKindView::None;
}

VehiclePhaseView toPhaseView(domain::VehiclePhase phase) {
    switch (phase) {
        case domain::VehiclePhase::Approaching: return VehiclePhaseView::Approaching;
        case domain::VehiclePhase::Queued: return VehiclePhaseView::Queued;
        case domain::VehiclePhase::CrossingEntry: return VehiclePhaseView::CrossingEntry;
        case domain::VehiclePhase::OnRing: return VehiclePhaseView::OnRing;
        case domain::VehiclePhase::ExitStorage: return VehiclePhaseView::ExitStorage;
        case domain::VehiclePhase::CrossingExit: return VehiclePhaseView::CrossingExit;
        case domain::VehiclePhase::Exited: return VehiclePhaseView::Exited;
    }
    return VehiclePhaseView::Exited;
}

WaitStateView toWaitView(domain::WaitReason reason) {
    switch (reason) {
        case domain::WaitReason::None: return WaitStateView::None;
        case domain::WaitReason::RedLight: return WaitStateView::RedLight;
        case domain::WaitReason::NoCredit: return WaitStateView::NoCredit;
        case domain::WaitReason::RingPriority: return WaitStateView::RingPriority;
        case domain::WaitReason::ArcFull: return WaitStateView::ArcFull;
        case domain::WaitReason::BankerUnsafe: return WaitStateView::BankerUnsafe;
        case domain::WaitReason::EmergencyInhibited: return WaitStateView::EmergencyInhibited;
        case domain::WaitReason::CrosswalkBusy: return WaitStateView::CrosswalkBusy;
    }
    return WaitStateView::None;
}

BranchLightView toLightView(domain::LightPhase phase, double clock) {
    switch (phase) {
        case domain::LightPhase::VV:
            return {VehicleLightColor::Green, PedLightColor::Red, "VV", clock};
        case domain::LightPhase::VO:
            return {VehicleLightColor::Orange, PedLightColor::Red, "VO", clock};
        case domain::LightPhase::TR1:
            return {VehicleLightColor::Red, PedLightColor::Red, "TR1", clock};
        case domain::LightPhase::PW:
            return {VehicleLightColor::Red, PedLightColor::Walk, "PW", clock};
        case domain::LightPhase::PC:
            return {VehicleLightColor::Red, PedLightColor::Flashing, "PC", clock};
        case domain::LightPhase::TR2:
            return {VehicleLightColor::Red, PedLightColor::Red, "TR2", clock};
        case domain::LightPhase::UR:
            return {VehicleLightColor::Red, PedLightColor::Red, "UR", clock};
    }
    return {};
}

} // namespace

struct SimulationController::Impl {
    domain::Simulation& simulation;
    SimulationRepository& repository;
    bool paused = false;
    double speedFactor = 1.0;
    std::optional<ScenarioId> activeScenario;
    std::vector<ScheduledEvent> pendingEvents;
    std::size_t nextEventIndex = 0;

    Impl(domain::Simulation& sim, SimulationRepository& repo)
        : simulation(sim), repository(repo) {}

    void executeCommand(const Command& cmd) {
        std::visit([this](const auto& c) { apply(c); }, cmd);
    }

    void apply(const AddVehicle& cmd) {
        const int n = simulation.config().branchCount;
        const int o = ((cmd.origin % n) + n) % n;
        int d = ((cmd.destination % n) + n) % n;
        if (d == o) {
            d = (o + 1) % n;
        }
        simulation.addVehicle(o, d);
    }

    void apply(const AddRandomVehicles& cmd) {
        simulation.addRandomVehicles(std::max(1, cmd.count));
    }

    void apply(const AddPedestrians& cmd) {
        simulation.addPedestrians(cmd.branch, std::max(1, cmd.count));
    }

    void apply(const SpawnEmergency& cmd) {
        const int n = simulation.config().branchCount;
        const int o = ((cmd.origin % n) + n) % n;
        int d = ((cmd.destination % n) + n) % n;
        if (d == o) {
            d = (o + std::max(1, n / 2)) % n;
        }
        simulation.spawnEmergency(o, d, toDomainEmergency(cmd.kind));
    }

    void apply(const SetBranchCount& cmd) {
        auto cfg = simulation.config();
        cfg.branchCount = std::clamp(cmd.branchCount, 3, 12);
        activeScenario.reset();
        pendingEvents.clear();
        nextEventIndex = 0;
        simulation.reset(cfg, simulation.admissionMode());
    }

    void apply(const SetCapacity& cmd) {
        auto cfg = simulation.config();
        cfg.arcCapacity = std::clamp(cmd.arcCapacity, 1, 4);
        cfg.exitStorageCapacity = cfg.arcCapacity;
        activeScenario.reset();
        pendingEvents.clear();
        nextEventIndex = 0;
        simulation.reset(cfg, simulation.admissionMode());
    }

    void apply(const SetPolicy& cmd) {
        simulation.setAdmissionMode(toDomainPolicy(cmd.policy));
    }

    void apply(const SetSpeed& cmd) {
        speedFactor = std::clamp(cmd.factor, kMinSpeed, kMaxSpeed);
    }

    void apply(const Pause&) { paused = true; }
    void apply(const Resume&) { paused = false; }

    void apply(const Step&) {
        if (nextEventIndex < pendingEvents.size() &&
            pendingEvents[nextEventIndex].triggerTime <= simulation.currentTime() + 0.5) {
            advanceSimWithEvents(pendingEvents[nextEventIndex].triggerTime - simulation.currentTime() + 0.01);
        } else {
            simulation.stepToNextEvent();
        }
    }

    void apply(const Reset&) {
        activeScenario.reset();
        pendingEvents.clear();
        nextEventIndex = 0;
        simulation.reset(simulation.config(), simulation.admissionMode());
    }

    void apply(const LoadScenario& cmd) {
        const auto plan = ScenarioCatalog::build(cmd.scenario);
        ScenarioCatalog::applyInitialSetup(plan, simulation);
        activeScenario = plan.id;
        pendingEvents = plan.events;
        nextEventIndex = 0;
        paused = false;

        if (plan.fastForwardTo > 0.0) {
            advanceSimWithEvents(plan.fastForwardTo);
            // Suite du scénario C à t = 28.0 : deux piétons s'engagent en B1.
            if (plan.id == ScenarioId::C) {
                simulation.addPedestrians(1, 2);
                simulation.setBranchLightPhase(1, domain::LightPhase::PW, 0.0);
            }
        } else {
            fireDueEvents();
        }
    }

    void fireDueEvents() {
        while (nextEventIndex < pendingEvents.size() &&
               pendingEvents[nextEventIndex].triggerTime <= simulation.currentTime() + kEps) {
            executeCommand(pendingEvents[nextEventIndex].action);
            ++nextEventIndex;
        }
    }

    void advanceSimWithEvents(double simDt) {
        const double target = simulation.currentTime() + std::max(0.0, simDt);
        fireDueEvents();
        while (simulation.currentTime() < target - kEps) {
            double nextTarget = target;
            if (nextEventIndex < pendingEvents.size()) {
                nextTarget = std::min(target, pendingEvents[nextEventIndex].triggerTime);
            }
            const double step = std::max(0.0, nextTarget - simulation.currentTime());
            if (step > kEps) {
                simulation.advance(step);
            }
            fireDueEvents();
            if (nextTarget >= target - kEps) {
                break;
            }
        }
    }

    Snapshot buildSnapshot() const {
        Snapshot snap;
        const auto& cfg = simulation.config();
        snap.branchCount = cfg.branchCount;
        snap.arcCapacity = cfg.arcCapacity;
        snap.exitStorageCapacity = cfg.exitStorageCapacity;
        snap.reservedEmergencyCredits = cfg.reservedEmergencyCredits;
        snap.timeSeconds = simulation.currentTime();
        snap.speedFactor = speedFactor;
        snap.paused = paused;
        snap.policy = fromDomainPolicy(simulation.admissionMode());
        snap.activeScenario = activeScenario;

        const auto& dl = simulation.lastDeadlock();
        snap.deadlockDetected = dl.detected;
        snap.deadlockReason = dl.reason;
        snap.deadlockCycleVehicleIds = dl.cycleVehicleIds;
        snap.deadlockCycleArcs = dl.cycleArcIndices;

        std::unordered_map<int, int> queueRanks;
        for (const auto& v : simulation.vehicles()) {
            if (v.phase == domain::VehiclePhase::Exited) {
                continue;
            }
            VehicleView vv;
            vv.id = v.id;
            vv.origin = v.origin;
            vv.destination = v.destination;
            vv.category = (v.category == domain::VehicleCategory::Emergency)
                              ? VehicleKindView::Emergency
                              : VehicleKindView::Normal;
            vv.emergencyKind = toEmergencyView(v.emergencyKind);
            vv.phase = toPhaseView(v.phase);
            vv.locationIndex = v.locationIndex;
            if (v.phaseEndTime > v.phaseStartTime + kEps) {
                vv.progress = std::clamp(
                    (snap.timeSeconds - v.phaseStartTime) / (v.phaseEndTime - v.phaseStartTime),
                    0.0, 1.0);
            }
            if (v.phase == domain::VehiclePhase::Queued) {
                vv.queueRank = queueRanks[v.locationIndex]++;
            }
            vv.waitState = toWaitView(v.waitReason);
            vv.inDeadlockCycle = std::find(
                dl.cycleVehicleIds.begin(), dl.cycleVehicleIds.end(), v.id) != dl.cycleVehicleIds.end();
            snap.vehicles.push_back(std::move(vv));
        }

        snap.queuesPerBranch = simulation.queueLengths();
        snap.exitStoragesPerBranch = simulation.exitStorageOccupancies();
        snap.crosswalkOccupiedPerBranch = simulation.crosswalkOccupied();
        snap.inhibitedBranches = simulation.inhibitedBranches();

        const auto& peds = simulation.pedestrians();
        for (const auto& p : peds) {
            snap.pedestriansWaitingPerBranch.push_back(p.waitingCount);
            snap.pedestriansCrossingPerBranch.push_back(p.crossingCount);
        }

        const auto phases = simulation.lightPhases();
        const auto clocks = simulation.lightClocks();
        for (std::size_t j = 0; j < phases.size(); ++j) {
            snap.lights.push_back(toLightView(phases[j], clocks[j]));
        }

        snap.normalCreditsRemaining = simulation.normalCreditsRemaining();
        snap.emergencyCreditsRemaining = simulation.emergencyCreditsRemaining();
        const int totalCr = std::max(0, cfg.branchCount * cfg.arcCapacity - 1);
        snap.maxEmergencyCredits = std::min(cfg.reservedEmergencyCredits, totalCr);
        snap.maxNormalCredits = std::max(0, totalCr - snap.maxEmergencyCredits);

        snap.arcOccupancies = simulation.arcOccupancies();
        for (const int occ : snap.arcOccupancies) {
            snap.totalRingOccupancy += occ;
        }
        snap.ringLimit = totalCr;

        const auto& inv = simulation.lastInvariants();
        snap.invariants = {inv.i1Ok, inv.i2Applicable, inv.i2Ok, inv.th1Ok, inv.i3Ok, inv.s3Ok};
        snap.bankerSafe = simulation.bankerSafeAdvice();

        snap.averageWaitSeconds = simulation.averageWaitTime();
        snap.maxWaitSeconds = simulation.maxWaitTime();
        snap.maxPedWaitSeconds = simulation.maxPedestrianWaitTime();
        snap.exitedCount = simulation.exitedVehicleCount();
        snap.throughputPerHour = simulation.throughputPerHour();
        snap.eventLog = simulation.eventLog();
        return snap;
    }
};

SimulationController::SimulationController(domain::Simulation& simulation,
                                           SimulationRepository& repository)
    : impl_(std::make_unique<Impl>(simulation, repository)) {
    publishNow();
}

SimulationController::~SimulationController() = default;

void SimulationController::handle(const Command& command) {
    impl_->executeCommand(command);
    publishNow();
}

void SimulationController::update(double realDt) {
    if (!impl_->paused) {
        const double clamped = std::clamp(realDt, 0.0, kMaxFrameDt);
        impl_->advanceSimWithEvents(clamped * impl_->speedFactor);
    }
    publishNow();
}

void SimulationController::publishNow() {
    impl_->repository.publish(impl_->buildSnapshot());
}

} // namespace app
