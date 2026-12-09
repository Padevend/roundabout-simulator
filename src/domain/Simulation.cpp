#include "Simulation.hpp"

#include "AdmissionPolicy.hpp"
#include "DeadlockDetector.hpp"
#include "EmergencyProtocol.hpp"
#include "InvariantChecker.hpp"
#include "RingIndex.hpp"
#include "RoundaboutBuilder.hpp"
#include "TrafficLightCycle.hpp"
#include "banker/Banker.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <optional>
#include <random>
#include <sstream>
#include <stdexcept>

namespace domain {

namespace {

constexpr double kTimeEps = 1e-9;
constexpr std::size_t kMaxEventLogEntries = 120;

std::string formatTime(double t) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << t << "s";
    return oss.str();
}

} // namespace

struct Simulation::Impl {
    RoundaboutConfig config;
    std::unique_ptr<AdmissionPolicy> policy;
    std::vector<TrafficLightCycle> lights;
    RoundaboutNet rn;
    EmergencyProtocol emergency;
    std::mt19937 rng;

    double time = 0.0;
    int nextVehicleId = 1;
    std::vector<Vehicle> vehicles;
    std::vector<PedestrianBranchState> pedestrians;
    InvariantReport lastInvariants;
    DeadlockReport lastDeadlock;
    bool lastBankerSafe = true;
    double maxPedWait = 0.0;
    std::vector<std::string> eventLog;

    Impl(const RoundaboutConfig& cfg, AdmissionMode mode)
        : config(cfg),
          policy(makeAdmissionPolicy(mode)),
          emergency(cfg),
          rng(cfg.rngSeed) {
        initAll(cfg, mode);
    }

    void initAll(const RoundaboutConfig& cfg, AdmissionMode mode) {
        config = cfg;
        policy = makeAdmissionPolicy(mode);
        emergency.reset(cfg);
        rng.seed(cfg.rngSeed);
        time = 0.0;
        nextVehicleId = 1;
        vehicles.clear();
        pedestrians.assign(static_cast<std::size_t>(cfg.branchCount), PedestrianBranchState{});
        lights.clear();
        for (int j = 0; j < cfg.branchCount; ++j) {
            lights.emplace_back(cfg);
        }
        rn = RoundaboutBuilder::build(
            cfg,
            [this]() -> const AdmissionPolicy& { return *policy; },
            [this]() -> const std::vector<TrafficLightCycle>& { return lights; });
        maxPedWait = 0.0;
        eventLog.clear();
        syncPlacesWithState();
        evaluateChecks();
    }

    void log(const std::string& msg) {
        eventLog.push_back("[" + formatTime(time) + "] " + msg);
        if (eventLog.size() > kMaxEventLogEntries) {
            eventLog.erase(eventLog.begin());
        }
    }

    Vehicle* findVehicle(int id) {
        for (auto& v : vehicles) {
            if (v.id == id) {
                return &v;
            }
        }
        return nullptr;
    }

    void syncPlacesWithState() {
        for (int j = 0; j < config.branchCount; ++j) {
            const auto sj = static_cast<std::size_t>(j);
            lights[sj].setWaitingPedestrians(pedestrians[sj].waitingCount);

            const bool green = lights[sj].isVehicleGreen();
            if (green && rn.petri.tokens(rn.fPlaces[sj]).empty()) {
                rn.petri.addToken(rn.fPlaces[sj], VehicleToken{0, j, j, VehicleCategory::Normal, j});
            } else if (!green && !rn.petri.tokens(rn.fPlaces[sj]).empty()) {
                rn.petri.clearPlace(rn.fPlaces[sj]);
            }

            const bool walk = lights[sj].isPedestrianWalk();
            if (walk && rn.petri.tokens(rn.gPlaces[sj]).empty()) {
                rn.petri.addToken(rn.gPlaces[sj], VehicleToken{0, j, j, VehicleCategory::Normal, j});
            } else if (!walk && !rn.petri.tokens(rn.gPlaces[sj]).empty()) {
                rn.petri.clearPlace(rn.gPlaces[sj]);
            }

            const bool inhib = emergency.isBranchInhibited(j);
            if (inhib && rn.petri.tokens(rn.uPlaces[sj]).empty()) {
                rn.petri.addToken(rn.uPlaces[sj], VehicleToken{0, j, j, VehicleCategory::Emergency, j});
            } else if (!inhib && !rn.petri.tokens(rn.uPlaces[sj]).empty()) {
                rn.petri.clearPlace(rn.uPlaces[sj]);
            }

            const int curW = static_cast<int>(rn.petri.tokens(rn.wPlaces[sj]).size());
            if (curW != pedestrians[sj].waitingCount) {
                rn.petri.clearPlace(rn.wPlaces[sj]);
                for (int w = 0; w < pedestrians[sj].waitingCount; ++w) {
                    rn.petri.addToken(rn.wPlaces[sj], VehicleToken{0, j, j, VehicleCategory::Normal, j});
                }
            }
        }
    }

    void consumeCredit(VehicleCategory category) {
        if (policy->mode() != AdmissionMode::CreditRegulation) {
            return;
        }
        std::vector<VehicleToken> kept;
        bool consumed = false;
        for (const auto& tok : rn.petri.tokens(rn.crPlace)) {
            if (!consumed && tok.color.category == category) {
                consumed = true;
                continue;
            }
            kept.push_back(tok.color);
        }
        rn.petri.clearPlace(rn.crPlace);
        for (const auto& k : kept) {
            rn.petri.addToken(rn.crPlace, k);
        }
    }

    void returnCredit(VehicleCategory category) {
        if (policy->mode() != AdmissionMode::CreditRegulation) {
            return;
        }
        rn.petri.addToken(rn.crPlace, VehicleToken{0, 0, 0, category, 0});
    }

    int findBranchIndex(const std::vector<std::size_t>& transitions, std::size_t tid) const {
        for (std::size_t j = 0; j < transitions.size(); ++j) {
            if (transitions[j] == tid) {
                return static_cast<int>(j);
            }
        }
        return -1;
    }

    void handleFiring(const math::TimedColoredPetriNet<VehicleToken>::FiringRecord& rec) {
        int branch = -1;
        if ((branch = findBranchIndex(rn.tEngNor, rec.transition)) >= 0 ||
            (branch = findBranchIndex(rn.tEngUrg, rec.transition)) >= 0) {
            const auto& tok = rec.boundColors[0];
            consumeCredit(tok.category);
            if (auto* v = findVehicle(tok.vehicleId)) {
                v->phase = VehiclePhase::CrossingEntry;
                v->locationIndex = branch;
                v->entryTime = time;
                v->phaseStartTime = time;
                v->phaseEndTime = time + config.crosswalkDuration;
                v->waitReason = WaitReason::None;
            }
            log("V" + std::to_string(tok.vehicleId) + " engage B" + std::to_string(branch));
            return;
        }

        if ((branch = findBranchIndex(rn.tLib, rec.transition)) >= 0) {
            const auto& tok = rec.boundColors[0];
            if (auto* v = findVehicle(tok.vehicleId)) {
                v->phase = VehiclePhase::OnRing;
                v->locationIndex = branch;
                v->phaseStartTime = time;
                v->phaseEndTime = time + config.arcTravelDuration;
                v->waitReason = WaitReason::None;
            }
            if (tok.category == VehicleCategory::Emergency) {
                emergency.liftBranch(branch);
                lights[static_cast<std::size_t>(branch)].setEmergencyActive(false);
                syncPlacesWithState();
                log("Urgence V" + std::to_string(tok.vehicleId) + " : U" + std::to_string(branch) + " leve");
            }
            return;
        }

        if ((branch = findBranchIndex(rn.tAdv, rec.transition)) >= 0) {
            const auto& tok = rec.boundColors[0];
            const int next = RingIndex(config.branchCount).next(branch);
            if (auto* v = findVehicle(tok.vehicleId)) {
                v->phase = VehiclePhase::OnRing;
                v->locationIndex = next;
                v->phaseStartTime = time;
                v->phaseEndTime = time + config.arcTravelDuration;
                v->waitReason = WaitReason::None;
            }
            if (tok.category == VehicleCategory::Emergency) {
                emergency.liftBranch(next);
                lights[static_cast<std::size_t>(next)].setEmergencyActive(false);
                syncPlacesWithState();
                log("Urgence V" + std::to_string(tok.vehicleId) + " passe B" + std::to_string(next));
            }
            return;
        }

        if ((branch = findBranchIndex(rn.tSor, rec.transition)) >= 0) {
            const auto& tok = rec.boundColors[0];
            returnCredit(tok.category);
            if (auto* v = findVehicle(tok.vehicleId)) {
                v->phase = VehiclePhase::ExitStorage;
                v->locationIndex = branch;
                v->phaseStartTime = time;
                v->phaseEndTime = time;
                v->waitReason = WaitReason::None;
            }
            log("V" + std::to_string(tok.vehicleId) + " sort vers S" + std::to_string(branch));
            return;
        }

        if ((branch = findBranchIndex(rn.tTrv, rec.transition)) >= 0) {
            const auto& tok = rec.boundColors[0];
            if (auto* v = findVehicle(tok.vehicleId)) {
                v->phase = VehiclePhase::CrossingExit;
                v->locationIndex = branch;
                v->phaseStartTime = time;
                v->phaseEndTime = time + config.crosswalkDuration;
                v->waitReason = WaitReason::None;
            }
            return;
        }

        if ((branch = findBranchIndex(rn.tFin, rec.transition)) >= 0) {
            const auto& tok = rec.boundColors[0];
            if (auto* v = findVehicle(tok.vehicleId)) {
                v->phase = VehiclePhase::Exited;
                v->exitTime = time;
                v->phaseStartTime = time;
                v->phaseEndTime = time;
                v->waitReason = WaitReason::None;
            }
            if (tok.category == VehicleCategory::Emergency) {
                emergency.clear();
                for (auto& l : lights) {
                    l.setEmergencyActive(false);
                }
                syncPlacesWithState();
                log("Urgence V" + std::to_string(tok.vehicleId) + " sortie du systeme");
            } else {
                log("V" + std::to_string(tok.vehicleId) + " sorti par c" + std::to_string(branch));
            }
            return;
        }

        if ((branch = findBranchIndex(rn.tDep, rec.transition)) >= 0) {
            auto& ped = pedestrians[static_cast<std::size_t>(branch)];
            if (ped.oldestWaitStart >= 0.0) {
                maxPedWait = std::max(maxPedWait, time - ped.oldestWaitStart);
            }
            ped.crossingActive = true;
            ped.crossingCount = ped.waitingCount;
            ped.waitingCount = 0;
            ped.oldestWaitStart = -1.0;
            syncPlacesWithState();
            log("Pietons traversent en B" + std::to_string(branch));
            return;
        }

        if ((branch = findBranchIndex(rn.tArr, rec.transition)) >= 0) {
            auto& ped = pedestrians[static_cast<std::size_t>(branch)];
            ped.crossingActive = false;
            ped.crossingCount = 0;
            log("Passage c" + std::to_string(branch) + " libere par pietons");
        }
    }

    void processApproachingEmergency() {
        if (!emergency.hasActiveEmergency()) {
            return;
        }
        const auto& em = *emergency.activeEmergency();
        if (!em.enteredQueue && time >= em.arrivalAtCrosswalk - kTimeEps) {
            emergency.markEnteredQueue();
            if (auto* v = findVehicle(em.vehicleId)) {
                v->phase = VehiclePhase::Queued;
                v->phaseStartTime = time;
            }
            rn.petri.addToken(
                rn.qPlaces[static_cast<std::size_t>(em.origin)],
                VehicleToken{em.vehicleId, em.origin, em.destination,
                             VehicleCategory::Emergency, em.origin});
            log("Urgence V" + std::to_string(em.vehicleId) + " arrive a c" + std::to_string(em.origin));
        }
    }

    void processReadyEvents() {
        processApproachingEmergency();
        syncPlacesWithState();
        while (auto rec = rn.petri.fireNextReady()) {
            handleFiring(*rec);
            syncPlacesWithState();
        }
        updateWaitReasons();
        evaluateChecks();
    }

    std::optional<double> computeNextEventTime() const {
        std::optional<double> best = rn.petri.nextEventTime();
        for (const auto& l : lights) {
            if (const auto d = l.nextTransitionDelay()) {
                const double t = time + *d;
                if (!best.has_value() || t < *best) {
                    best = t;
                }
            }
        }
        if (emergency.hasActiveEmergency()) {
            const auto& em = *emergency.activeEmergency();
            if (!em.enteredQueue) {
                if (!best.has_value() || em.arrivalAtCrosswalk < *best) {
                    best = em.arrivalAtCrosswalk;
                }
            }
        }
        return best;
    }

    void updateWaitReasons() {
        const RingIndex ring(config.branchCount);
        const auto& m = rn.petri.marking();
        const int norCr = countCreditsByCategory(VehicleCategory::Normal);
        std::vector<int> freeSlots;
        std::vector<RingVehicleView> ringViews;
        for (int k = 0; k < config.branchCount; ++k) {
            const auto sk = static_cast<std::size_t>(k);
            freeSlots.push_back(static_cast<int>(m[rn.aLibPlaces[sk]].size()));
            for (const auto& tok : m[rn.aPlaces[sk]]) {
                ringViews.push_back({tok.color.origin, tok.color.destination, k, tok.color.category});
            }
        }

        for (auto& v : vehicles) {
            if (v.phase == VehiclePhase::Queued) {
                v.waitReason = diagnoseQueueWait(v, ring, m, norCr, freeSlots, ringViews);
            } else if (v.phase == VehiclePhase::ExitStorage) {
                const auto sj = static_cast<std::size_t>(v.locationIndex);
                v.waitReason = m[rn.cPlaces[sj]].empty() ? WaitReason::CrosswalkBusy : WaitReason::None;
            } else {
                v.waitReason = WaitReason::None;
            }
        }
    }

    WaitReason diagnoseQueueWait(const Vehicle& v,
                                 const RingIndex& ring,
                                 const math::TimedColoredPetriNet<VehicleToken>::Marking& m,
                                 int norCr,
                                 const std::vector<int>& freeSlots,
                                 const std::vector<RingVehicleView>& ringViews) const {
        const auto sj = static_cast<std::size_t>(v.locationIndex);
        if (v.category == VehicleCategory::Normal && emergency.isBranchInhibited(v.locationIndex)) {
            return WaitReason::EmergencyInhibited;
        }
        if (v.category == VehicleCategory::Normal && !lights[sj].isVehicleGreen()) {
            return WaitReason::RedLight;
        }
        if (m[rn.cPlaces[sj]].empty()) {
            return WaitReason::CrosswalkBusy;
        }
        if (m[rn.aLibPlaces[sj]].empty()) {
            return WaitReason::ArcFull;
        }
        const AdmissionContext ctx{
            config,
            VehicleToken{v.id, v.origin, v.destination, v.category, v.locationIndex},
            norCr,
            countCreditsByCategory(VehicleCategory::Emergency),
            freeSlots,
            ringViews
        };
        const auto decision = policy->evaluate(ctx);
        if (!decision.allowed) {
            return decision.reason;
        }
        if (v.category == VehicleCategory::Normal && policy->mode() != AdmissionMode::NoRegulation) {
            const int prev = ring.prev(v.locationIndex);
            for (const auto& w : m[rn.aPlaces[static_cast<std::size_t>(prev)]]) {
                if (w.color.destination != v.locationIndex) {
                    return WaitReason::RingPriority;
                }
            }
        }
        return WaitReason::None;
    }

    int countCreditsByCategory(VehicleCategory cat) const {
        int count = 0;
        for (const auto& tok : rn.petri.tokens(rn.crPlace)) {
            if (tok.color.category == cat) {
                ++count;
            }
        }
        return count;
    }

    void evaluateChecks() {
        lastInvariants = InvariantChecker::check(config, rn, lights, policy->mode());
        lastDeadlock = DeadlockDetector::detect(config, rn, *policy);

        const auto& m = rn.petri.marking();
        math::BankerState state;
        for (int k = 0; k < config.branchCount; ++k) {
            const auto sk = static_cast<std::size_t>(k);
            state.available.push_back(static_cast<int>(m[rn.aLibPlaces[sk]].size()));
            for (const auto& tok : m[rn.aPlaces[sk]]) {
                std::vector<int> alloc(static_cast<std::size_t>(config.branchCount), 0);
                std::vector<int> max(static_cast<std::size_t>(config.branchCount), 0);
                alloc[sk] = 1;
                int cur = k;
                const RingIndex ring(config.branchCount);
                while (cur != tok.color.destination) {
                    max[static_cast<std::size_t>(cur)] = 1;
                    cur = ring.next(cur);
                }
                state.alloc.push_back(std::move(alloc));
                state.max.push_back(std::move(max));
            }
        }
        lastBankerSafe = math::Banker::checkSafeState(state).safe;
    }

    void accumulateWaits(double dtStep) {
        for (auto& v : vehicles) {
            if (v.phase == VehiclePhase::Queued || v.phase == VehiclePhase::ExitStorage) {
                v.totalWaitTime += dtStep;
            }
        }
    }
};

Simulation::Simulation(const RoundaboutConfig& config, AdmissionMode mode)
    : impl_(std::make_unique<Impl>(config, mode)) {}

Simulation::~Simulation() = default;

void Simulation::advance(double dt) {
    if (dt < 0.0) {
        throw std::invalid_argument("Le pas de temps doit etre positif.");
    }
    advanceTo(impl_->time + dt);
}

void Simulation::advanceTo(double targetTime) {
    if (targetTime < impl_->time - kTimeEps) {
        throw std::invalid_argument("L'horloge ne peut pas reculer.");
    }
    impl_->processReadyEvents();
    constexpr int kMaxSteps = 10000;
    for (int iter = 0; iter < kMaxSteps && impl_->time < targetTime - kTimeEps; ++iter) {
        const auto nextEv = impl_->computeNextEventTime();
        const double nextT = nextEv.has_value() ? std::min(targetTime, std::max(impl_->time, *nextEv)) : targetTime;
        const double step = nextT - impl_->time;
        if (step > 0.0) {
            for (auto& l : impl_->lights) {
                l.advance(step);
            }
            impl_->accumulateWaits(step);
            impl_->time = nextT;
            impl_->rn.petri.setClock(impl_->time);
        }
        impl_->processReadyEvents();
        if (step <= kTimeEps && nextEv.has_value() && *nextEv <= impl_->time + kTimeEps) {
            // Aucun progrès temporel possible sur cet événement : on avance d'un micro-pas.
            const double micro = std::min(kTimeEps * 10.0, targetTime - impl_->time);
            if (micro <= 0.0) {
                break;
            }
            for (auto& l : impl_->lights) {
                l.advance(micro);
            }
            impl_->time += micro;
            impl_->rn.petri.setClock(impl_->time);
            impl_->processReadyEvents();
        }
        if (nextT >= targetTime - kTimeEps && (!nextEv.has_value() || *nextEv > targetTime + kTimeEps)) {
            break;
        }
    }
    if (impl_->time < targetTime - kTimeEps) {
        const double step = targetTime - impl_->time;
        for (auto& l : impl_->lights) {
            l.advance(step);
        }
        impl_->accumulateWaits(step);
        impl_->time = targetTime;
        impl_->rn.petri.setClock(impl_->time);
        impl_->processReadyEvents();
    }
}

void Simulation::stepToNextEvent() {
    impl_->processReadyEvents();
    const auto nextEv = impl_->computeNextEventTime();
    if (!nextEv.has_value()) {
        advance(1.0);
        return;
    }
    const double target = std::max(impl_->time + 0.05, *nextEv);
    advanceTo(target);
}

void Simulation::reset(const RoundaboutConfig& config, AdmissionMode mode) {
    impl_->initAll(config, mode);
}

void Simulation::setAdmissionMode(AdmissionMode mode) {
    impl_->policy = makeAdmissionPolicy(mode);
    if (mode == AdmissionMode::CreditRegulation) {
        // Resynchronise les crédits pour maintenir (I2) = nK - 1.
        int norOnRing = 0;
        int urgOnRing = 0;
        for (int k = 0; k < impl_->config.branchCount; ++k) {
            for (const auto& tok : impl_->rn.petri.tokens(impl_->rn.aPlaces[static_cast<std::size_t>(k)])) {
                if (tok.color.category == VehicleCategory::Emergency) ++urgOnRing;
                else ++norOnRing;
            }
        }
        const int total = impl_->config.branchCount * impl_->config.arcCapacity - 1;
        const int reserved = std::min(impl_->config.reservedEmergencyCredits, std::max(0, total));
        const int norCr = std::max(0, (total - reserved) - norOnRing);
        const int urgCr = std::max(0, reserved - urgOnRing);
        impl_->rn.petri.clearPlace(impl_->rn.crPlace);
        for (int i = 0; i < norCr; ++i) {
            impl_->rn.petri.addToken(impl_->rn.crPlace, VehicleToken{0, 0, 0, VehicleCategory::Normal, 0});
        }
        for (int i = 0; i < urgCr; ++i) {
            impl_->rn.petri.addToken(impl_->rn.crPlace, VehicleToken{0, 0, 0, VehicleCategory::Emergency, 0});
        }
    }
    impl_->processReadyEvents();
}

AdmissionMode Simulation::admissionMode() const noexcept {
    return impl_->policy->mode();
}

int Simulation::addVehicle(int origin,
                           int destination,
                           VehicleCategory category,
                           EmergencyKind kind) {
    const RingIndex ring(impl_->config.branchCount);
    const int o = ring.wrap(origin);
    const int d = ring.wrap(destination);
    if (o == d) {
        throw std::invalid_argument("Hypothese H3 : o != d (pas de demi-tour).");
    }

    const int id = impl_->nextVehicleId++;
    Vehicle v;
    v.id = id;
    v.origin = o;
    v.destination = d;
    v.category = category;
    v.emergencyKind = kind;
    v.phase = VehiclePhase::Queued;
    v.locationIndex = o;
    v.arrivalTime = impl_->time;
    v.phaseStartTime = impl_->time;
    impl_->vehicles.push_back(v);

    impl_->rn.petri.addToken(
        impl_->rn.qPlaces[static_cast<std::size_t>(o)],
        VehicleToken{id, o, d, category, o});
    impl_->log("Arrivee V" + std::to_string(id) + " (B" + std::to_string(o) + "->B" + std::to_string(d) + ")");
    impl_->processReadyEvents();
    return id;
}

void Simulation::addRandomVehicles(int count) {
    std::uniform_int_distribution<int> branchDist(0, impl_->config.branchCount - 1);
    std::uniform_int_distribution<int> offsetDist(1, impl_->config.branchCount - 1);
    const RingIndex ring(impl_->config.branchCount);
    for (int i = 0; i < count; ++i) {
        const int o = branchDist(impl_->rng);
        const int d = ring.next(o, offsetDist(impl_->rng));
        addVehicle(o, d, VehicleCategory::Normal, EmergencyKind::None);
    }
}

void Simulation::addPedestrians(int branch, int count) {
    if (count <= 0) {
        return;
    }
    const int j = RingIndex(impl_->config.branchCount).wrap(branch);
    auto& ped = impl_->pedestrians[static_cast<std::size_t>(j)];
    if (ped.waitingCount == 0 && !ped.crossingActive) {
        ped.oldestWaitStart = impl_->time;
    }
    ped.waitingCount += count;
    impl_->log(std::to_string(count) + " pieton(s) en B" + std::to_string(j));
    impl_->processReadyEvents();
}

int Simulation::spawnEmergency(int origin, int destination, EmergencyKind kind) {
    if (impl_->emergency.hasActiveEmergency()) {
        impl_->log("Urgence ignoree : une urgence est deja active (H7)");
        return -1;
    }
    const RingIndex ring(impl_->config.branchCount);
    const int o = ring.wrap(origin);
    const int d = ring.wrap(destination);
    if (o == d) {
        throw std::invalid_argument("Hypothese H3 : o != d.");
    }

    const int id = impl_->nextVehicleId++;
    const auto em = impl_->emergency.detect(id, o, d, kind, impl_->time);

    Vehicle v;
    v.id = id;
    v.origin = o;
    v.destination = d;
    v.category = VehicleCategory::Emergency;
    v.emergencyKind = kind;
    v.phase = VehiclePhase::Approaching;
    v.locationIndex = o;
    v.arrivalTime = impl_->time;
    v.phaseStartTime = impl_->time;
    v.phaseEndTime = em.arrivalAtCrosswalk;
    impl_->vehicles.push_back(v);

    for (const int b : em.routeBranches) {
        impl_->lights[static_cast<std::size_t>(b)].setEmergencyActive(true);
    }
    impl_->log("Detection urgence V" + std::to_string(id) + " (B" + std::to_string(o) + "->B" + std::to_string(d) + ")");
    impl_->processReadyEvents();
    return id;
}

void Simulation::setBranchLightPhase(int branch, LightPhase phase, double phaseClock) {
    const int j = RingIndex(impl_->config.branchCount).wrap(branch);
    impl_->lights[static_cast<std::size_t>(j)].forcePhase(phase, phaseClock);
    impl_->processReadyEvents();
}

double Simulation::currentTime() const noexcept { return impl_->time; }
const RoundaboutConfig& Simulation::config() const noexcept { return impl_->config; }
const std::vector<Vehicle>& Simulation::vehicles() const noexcept { return impl_->vehicles; }
const std::vector<PedestrianBranchState>& Simulation::pedestrians() const noexcept { return impl_->pedestrians; }

std::vector<LightPhase> Simulation::lightPhases() const {
    std::vector<LightPhase> out;
    out.reserve(impl_->lights.size());
    for (const auto& l : impl_->lights) out.push_back(l.phase());
    return out;
}

std::vector<double> Simulation::lightClocks() const {
    std::vector<double> out;
    out.reserve(impl_->lights.size());
    for (const auto& l : impl_->lights) out.push_back(l.clock());
    return out;
}

const std::vector<bool>& Simulation::inhibitedBranches() const noexcept {
    return impl_->emergency.inhibitedBranches();
}

std::vector<int> Simulation::arcOccupancies() const {
    std::vector<int> out;
    for (const auto p : impl_->rn.aPlaces) {
        out.push_back(static_cast<int>(impl_->rn.petri.tokens(p).size()));
    }
    return out;
}

std::vector<int> Simulation::queueLengths() const {
    std::vector<int> out;
    for (const auto p : impl_->rn.qPlaces) {
        out.push_back(static_cast<int>(impl_->rn.petri.tokens(p).size()));
    }
    return out;
}

std::vector<int> Simulation::exitStorageOccupancies() const {
    std::vector<int> out;
    for (const auto p : impl_->rn.sPlaces) {
        out.push_back(static_cast<int>(impl_->rn.petri.tokens(p).size()));
    }
    return out;
}

std::vector<bool> Simulation::crosswalkOccupied() const {
    std::vector<bool> out;
    for (const auto p : impl_->rn.cPlaces) {
        out.push_back(impl_->rn.petri.tokens(p).empty());
    }
    return out;
}

int Simulation::normalCreditsRemaining() const noexcept {
    return impl_->countCreditsByCategory(VehicleCategory::Normal);
}

int Simulation::emergencyCreditsRemaining() const noexcept {
    return impl_->countCreditsByCategory(VehicleCategory::Emergency);
}

const InvariantReport& Simulation::lastInvariants() const noexcept { return impl_->lastInvariants; }
const DeadlockReport& Simulation::lastDeadlock() const noexcept { return impl_->lastDeadlock; }
bool Simulation::bankerSafeAdvice() const { return impl_->lastBankerSafe; }

double Simulation::averageWaitTime() const noexcept {
    if (impl_->vehicles.empty()) return 0.0;
    double sum = 0.0;
    for (const auto& v : impl_->vehicles) sum += v.totalWaitTime;
    return sum / static_cast<double>(impl_->vehicles.size());
}

double Simulation::maxWaitTime() const noexcept {
    double best = 0.0;
    for (const auto& v : impl_->vehicles) best = std::max(best, v.totalWaitTime);
    return best;
}

double Simulation::maxPedestrianWaitTime() const noexcept { return impl_->maxPedWait; }

int Simulation::exitedVehicleCount() const noexcept {
    int count = 0;
    for (const auto& v : impl_->vehicles) {
        if (v.phase == VehiclePhase::Exited) ++count;
    }
    return count;
}

double Simulation::throughputPerHour() const noexcept {
    if (impl_->time <= kTimeEps) return 0.0;
    return static_cast<double>(exitedVehicleCount()) * (3600.0 / impl_->time);
}

const std::vector<std::string>& Simulation::eventLog() const noexcept { return impl_->eventLog; }

} // namespace domain
