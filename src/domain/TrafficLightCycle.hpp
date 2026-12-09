#pragma once

#include "Entities.hpp"
#include "RoundaboutConfig.hpp"
#include "automata/TimedAutomaton.hpp"

#include <memory>
#include <optional>

namespace domain {

// Automate temporisé d'une branche j (Fig. 3, §5.1).
class TrafficLightCycle {
public:
    explicit TrafficLightCycle(const RoundaboutConfig& config);

    void setWaitingPedestrians(int count) noexcept { ctx_->waitingPedestrians = count; }
    int waitingPedestrians() const noexcept { return ctx_->waitingPedestrians; }

    // Active ou lève la préemption d'urgence urg_j sur cette branche.
    void setEmergencyActive(bool active);
    bool isEmergencyActive() const noexcept { return ctx_->emergencyActive; }

    void forcePhase(LightPhase phase, double clock = 0.0);
    void advance(double dt);

    LightPhase phase() const noexcept;
    double clock() const noexcept;
    std::optional<double> nextTransitionDelay() const;

    bool isVehicleGreen() const noexcept;
    bool isVehicleOrange() const noexcept;
    bool isPedestrianWalk() const noexcept;
    bool isPedestrianFlashing() const noexcept;
    bool isPedestrianPhaseActive() const noexcept;

private:
    struct Context {
        int waitingPedestrians = 0;
        bool emergencyActive = false;
    };

    void buildAutomaton();
    math::TimedAutomaton::StateId stateIdFor(LightPhase p) const noexcept;

    RoundaboutConfig config_;
    std::shared_ptr<Context> ctx_;
    math::TimedAutomaton automaton_;

    math::TimedAutomaton::StateId sVV_ = 0;
    math::TimedAutomaton::StateId sVO_ = 0;
    math::TimedAutomaton::StateId sTR1_ = 0;
    math::TimedAutomaton::StateId sPW_ = 0;
    math::TimedAutomaton::StateId sPC_ = 0;
    math::TimedAutomaton::StateId sTR2_ = 0;
    math::TimedAutomaton::StateId sUR_ = 0;
};

} // namespace domain
