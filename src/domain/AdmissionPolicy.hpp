#pragma once

#include "Entities.hpp"
#include "RoundaboutConfig.hpp"

#include <memory>
#include <vector>

namespace domain {

struct RingVehicleView {
    int origin = 0;
    int destination = 0;
    int currentArc = 0;
    VehicleCategory category = VehicleCategory::Normal;
};

struct AdmissionContext {
    const RoundaboutConfig& config;
    const VehicleToken& candidate;
    int normalCreditsRemaining = 0;
    int emergencyCreditsRemaining = 0;
    const std::vector<int>& arcFreeSlots;
    const std::vector<RingVehicleView>& ringVehicles;
};

struct AdmissionDecision {
    bool allowed = false;
    WaitReason reason = WaitReason::None;
    bool bankerSafe = true;
};

// Stratégie d'admission à l'entrée du rond-point (injectée comme garde de t_eng).
class AdmissionPolicy {
public:
    virtual ~AdmissionPolicy() = default;
    virtual AdmissionMode mode() const noexcept = 0;
    virtual AdmissionDecision evaluate(const AdmissionContext& ctx) const = 0;
};

// Scénario A : aucune régulation (entrants prioritaires, pas de crédit).
class NoRegulation final : public AdmissionPolicy {
public:
    AdmissionMode mode() const noexcept override { return AdmissionMode::NoRegulation; }
    AdmissionDecision evaluate(const AdmissionContext& ctx) const override;
};

// Règle des nK - 1 crédits avec r crédits réservés aux urgences (Th. 1).
class CreditRegulation final : public AdmissionPolicy {
public:
    AdmissionMode mode() const noexcept override { return AdmissionMode::CreditRegulation; }
    AdmissionDecision evaluate(const AdmissionContext& ctx) const override;
};

// Algorithme du banquier exact sur les n arcs (§7).
class BankerRegulation final : public AdmissionPolicy {
public:
    AdmissionMode mode() const noexcept override { return AdmissionMode::BankerRegulation; }
    AdmissionDecision evaluate(const AdmissionContext& ctx) const override;
};

std::unique_ptr<AdmissionPolicy> makeAdmissionPolicy(AdmissionMode mode);

} // namespace domain
