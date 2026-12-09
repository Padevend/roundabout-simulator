#include "EmergencyProtocol.hpp"
#include "RingIndex.hpp"

#include <algorithm>
#include <stdexcept>

namespace domain {

EmergencyProtocol::EmergencyProtocol(const RoundaboutConfig& config)
    : config_(config), inhibited_(static_cast<std::size_t>(config.branchCount), false) {}

void EmergencyProtocol::reset(const RoundaboutConfig& config) {
    config_ = config;
    active_.reset();
    inhibited_.assign(static_cast<std::size_t>(config.branchCount), false);
    scheduler_.clear();
}

ActiveEmergency EmergencyProtocol::detect(int vehicleId,
                                          int origin,
                                          int destination,
                                          EmergencyKind kind,
                                          double now) {
    if (active_.has_value()) {
        throw std::logic_error("Hypothese H7 : un seul vehicule prioritaire a la fois.");
    }
    const RingIndex ring(config_.branchCount);
    const double travelTime = config_.detectionDistance / config_.emergencySpeed;

    ActiveEmergency em;
    em.vehicleId = vehicleId;
    em.origin = origin;
    em.destination = destination;
    em.kind = kind;
    em.detectedAt = now;
    em.arrivalAtCrosswalk = now + travelTime;

    int cur = origin;
    while (true) {
        em.routeBranches.push_back(cur);
        inhibited_[static_cast<std::size_t>(cur)] = true;
        if (cur == destination) {
            break;
        }
        cur = ring.next(cur);
    }

    scheduler_.enqueue(vehicleId, 100);
    active_ = em;
    return em;
}

void EmergencyProtocol::markEnteredQueue() noexcept {
    if (active_.has_value()) {
        active_->enteredQueue = true;
    }
}

void EmergencyProtocol::liftBranch(int branch) {
    if (branch >= 0 && branch < config_.branchCount) {
        inhibited_[static_cast<std::size_t>(branch)] = false;
    }
}

void EmergencyProtocol::clear() {
    active_.reset();
    std::fill(inhibited_.begin(), inhibited_.end(), false);
    scheduler_.completeActive();
}

bool EmergencyProtocol::isBranchInhibited(int branch) const {
    if (branch < 0 || branch >= config_.branchCount) {
        return false;
    }
    return inhibited_[static_cast<std::size_t>(branch)];
}

} // namespace domain
