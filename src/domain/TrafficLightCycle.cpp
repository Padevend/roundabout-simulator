#include "TrafficLightCycle.hpp"

namespace domain {

TrafficLightCycle::TrafficLightCycle(const RoundaboutConfig& config)
    : config_(config), ctx_(std::make_shared<Context>()) {
    buildAutomaton();
}

void TrafficLightCycle::buildAutomaton() {
    sVV_ = automaton_.addState("VV", config_.greenVehicleDuration);
    sVO_ = automaton_.addState("VO", config_.orangeDuration);
    sTR1_ = automaton_.addState("TR1", config_.allRedDuration);
    sPW_ = automaton_.addState("PW", config_.pedWalkDuration);
    sPC_ = automaton_.addState("PC", config_.pedClearanceDuration);
    sTR2_ = automaton_.addState("TR2", config_.allRedDuration);
    sUR_ = automaton_.addState("UR", std::nullopt);

    constexpr double kGuardEps = 1e-9;
    const auto ctx = ctx_;
    const auto cfg = config_;

    automaton_.addTransition({sVV_, sVO_, [ctx, cfg](double x) {
        return !ctx->emergencyActive && x + kGuardEps >= cfg.greenVehicleDuration;
    }, true, "VV->VO"});

    automaton_.addTransition({sVO_, sTR1_, [ctx, cfg](double x) {
        return !ctx->emergencyActive && x + kGuardEps >= cfg.orangeDuration;
    }, true, "VO->TR1"});

    automaton_.addTransition({sTR1_, sPW_, [ctx, cfg](double x) {
        return !ctx->emergencyActive && x + kGuardEps >= cfg.allRedDuration && ctx->waitingPedestrians > 0;
    }, true, "TR1->PW"});

    automaton_.addTransition({sTR1_, sVV_, [ctx, cfg](double x) {
        return !ctx->emergencyActive && x + kGuardEps >= cfg.allRedDuration && ctx->waitingPedestrians == 0;
    }, true, "TR1->VV"});

    automaton_.addTransition({sPW_, sPC_, [cfg](double x) {
        return x + kGuardEps >= cfg.pedWalkDuration;
    }, true, "PW->PC"});

    // À la fin du dégagement, bascule vers UR si l'urgence est toujours active.
    automaton_.addTransition({sPC_, sUR_, [ctx, cfg](double x) {
        return ctx->emergencyActive && x + kGuardEps >= cfg.pedClearanceDuration;
    }, true, "PC->UR"});

    automaton_.addTransition({sPC_, sTR2_, [ctx, cfg](double x) {
        return !ctx->emergencyActive && x + kGuardEps >= cfg.pedClearanceDuration;
    }, true, "PC->TR2"});

    automaton_.addTransition({sTR2_, sVV_, [ctx, cfg](double x) {
        return !ctx->emergencyActive && x + kGuardEps >= cfg.allRedDuration;
    }, true, "TR2->VV"});

    automaton_.setInitialState(sVV_, 0.0);
}

void TrafficLightCycle::setEmergencyActive(bool active) {
    if (active == ctx_->emergencyActive) {
        return;
    }
    ctx_->emergencyActive = active;
    const LightPhase cur = phase();
    if (ctx_->emergencyActive) {
        // Fig. 3 : depuis PW, abrège la marche et déclenche PC ; sinon va en UR.
        if (cur == LightPhase::PW) {
            automaton_.forceState(sPC_, true);
        } else if (cur != LightPhase::PC) {
            automaton_.forceState(sUR_, true);
        }
    } else if (cur == LightPhase::UR) {
        // Fin d'urgence : démarre une phase piétonne différée s'il y a attente, sinon VV (§10 C).
        if (ctx_->waitingPedestrians > 0) {
            automaton_.forceState(sPW_, true);
        } else {
            automaton_.forceState(sVV_, true);
        }
    }
}

void TrafficLightCycle::forcePhase(LightPhase p, double clock) {
    automaton_.setInitialState(stateIdFor(p), clock);
}

void TrafficLightCycle::advance(double dt) {
    automaton_.advance(dt);
}

LightPhase TrafficLightCycle::phase() const noexcept {
    const auto s = automaton_.currentState();
    if (s == sVV_) return LightPhase::VV;
    if (s == sVO_) return LightPhase::VO;
    if (s == sTR1_) return LightPhase::TR1;
    if (s == sPW_) return LightPhase::PW;
    if (s == sPC_) return LightPhase::PC;
    if (s == sTR2_) return LightPhase::TR2;
    return LightPhase::UR;
}

double TrafficLightCycle::clock() const noexcept {
    return automaton_.clock();
}

std::optional<double> TrafficLightCycle::nextTransitionDelay() const {
    return automaton_.timeToInvariantBound();
}

bool TrafficLightCycle::isVehicleGreen() const noexcept {
    return phase() == LightPhase::VV;
}

bool TrafficLightCycle::isVehicleOrange() const noexcept {
    return phase() == LightPhase::VO;
}

bool TrafficLightCycle::isPedestrianWalk() const noexcept {
    return phase() == LightPhase::PW;
}

bool TrafficLightCycle::isPedestrianFlashing() const noexcept {
    return phase() == LightPhase::PC;
}

bool TrafficLightCycle::isPedestrianPhaseActive() const noexcept {
    const LightPhase p = phase();
    return p == LightPhase::PW || p == LightPhase::PC;
}

math::TimedAutomaton::StateId TrafficLightCycle::stateIdFor(LightPhase p) const noexcept {
    switch (p) {
        case LightPhase::VV: return sVV_;
        case LightPhase::VO: return sVO_;
        case LightPhase::TR1: return sTR1_;
        case LightPhase::PW: return sPW_;
        case LightPhase::PC: return sPC_;
        case LightPhase::TR2: return sTR2_;
        case LightPhase::UR: return sUR_;
    }
    return sVV_;
}

} // namespace domain
