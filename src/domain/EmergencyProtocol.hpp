#pragma once

#include "Entities.hpp"
#include "RoundaboutConfig.hpp"
#include "scheduling/PriorityScheduler.hpp"

#include <optional>
#include <vector>

namespace domain {

struct ActiveEmergency {
    int vehicleId = 0;
    int origin = 0;
    int destination = 0;
    EmergencyKind kind = EmergencyKind::Ambulance;
    double detectedAt = 0.0;
    double arrivalAtCrosswalk = 0.0;
    bool enteredQueue = false;
    std::vector<int> routeBranches; // Branches o, o+1, ..., d dont U_j est marqué
};

// Protocole d'urgence à préemption et file à priorités (§8).
class EmergencyProtocol {
public:
    explicit EmergencyProtocol(const RoundaboutConfig& config);

    void reset(const RoundaboutConfig& config);
    bool hasActiveEmergency() const noexcept { return active_.has_value(); }
    const std::optional<ActiveEmergency>& activeEmergency() const noexcept { return active_; }

    // Détection à d_d : calcule l'instant d'arrivée à c_o et les branches de l'itinéraire.
    ActiveEmergency detect(int vehicleId,
                           int origin,
                           int destination,
                           EmergencyKind kind,
                           double now);

    void markEnteredQueue() noexcept;
    void liftBranch(int branch);
    void clear();

    bool isBranchInhibited(int branch) const;
    const std::vector<bool>& inhibitedBranches() const noexcept { return inhibited_; }

private:
    RoundaboutConfig config_;
    std::optional<ActiveEmergency> active_;
    std::vector<bool> inhibited_;
    math::PriorityScheduler<int> scheduler_;
};

} // namespace domain
