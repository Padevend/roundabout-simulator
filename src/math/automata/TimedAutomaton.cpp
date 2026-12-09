#include "TimedAutomaton.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace math {

TimedAutomaton::StateId TimedAutomaton::addState(std::string name,
                                                 std::optional<double> maxClock) {
    if (maxClock.has_value() && *maxClock < 0.0) {
        throw std::invalid_argument("L'invariant d'horloge doit être positif.");
    }
    const StateId id = states_.size();
    states_.push_back(StateDef{std::move(name), maxClock});
    return id;
}

TimedAutomaton::TransitionId TimedAutomaton::addTransition(TransitionDef def) {
    if (def.from >= states_.size() || def.to >= states_.size()) {
        throw std::out_of_range("État de transition hors bornes.");
    }
    const TransitionId id = transitions_.size();
    transitions_.push_back(std::move(def));
    return id;
}

void TimedAutomaton::setInitialState(StateId state, double initialClock) {
    if (state >= states_.size()) {
        throw std::out_of_range("État initial hors bornes.");
    }
    currentState_ = state;
    clock_ = std::max(0.0, initialClock);
}

void TimedAutomaton::forceState(StateId target, bool resetClock) {
    if (target >= states_.size()) {
        throw std::out_of_range("État cible hors bornes.");
    }
    currentState_ = target;
    if (resetClock) {
        clock_ = 0.0;
    }
}

const std::string& TimedAutomaton::currentStateName() const {
    return states_.at(currentState_).name;
}

std::optional<double> TimedAutomaton::timeToInvariantBound() const {
    const auto& inv = states_.at(currentState_).maxClock;
    if (!inv.has_value()) {
        return std::nullopt;
    }
    return std::max(0.0, *inv - clock_);
}

bool TimedAutomaton::tryStep() {
    for (const auto& t : transitions_) {
        if (t.from != currentState_) {
            continue;
        }
        if (!t.guard || t.guard(clock_)) {
            currentState_ = t.to;
            if (t.resetClock) {
                clock_ = 0.0;
            }
            return true;
        }
    }
    return false;
}

void TimedAutomaton::advance(double dt) {
    if (dt < 0.0) {
        throw std::invalid_argument("Le pas de temps doit être positif.");
    }
    constexpr double kEps = 1e-9;
    double remaining = dt;

    // Franchit les transitions en respectant la borne d'invariant x <= c.
    while (remaining > kEps || tryStep()) {
        if (tryStep()) {
            continue;
        }
        const auto bound = timeToInvariantBound();
        const double step = bound.has_value() ? std::min(remaining, *bound) : remaining;
        clock_ += step;
        if (bound.has_value() && std::abs(step - *bound) <= 1e-12) {
            clock_ = *states_[currentState_].maxClock;
        }
        remaining -= step;
        if (!tryStep() && remaining <= kEps) {
            break;
        }
        if (bound.has_value() && *bound <= kEps && !tryStep()) {
            // Invariant atteint sans transition franchissable : on s'arrête sur la borne.
            break;
        }
    }
    tryStep();
}

} // namespace math
