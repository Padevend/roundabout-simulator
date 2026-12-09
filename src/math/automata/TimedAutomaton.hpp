#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace math {

// Automate temporisé déterministe à une horloge x (Alur & Dill [3], §5.1).
class TimedAutomaton {
public:
    using StateId = std::size_t;
    using TransitionId = std::size_t;
    using GuardFn = std::function<bool(double clock)>;

    struct StateDef {
        std::string name;
        std::optional<double> maxClock; // Invariant x <= c
    };

    struct TransitionDef {
        StateId from = 0;
        StateId to = 0;
        GuardFn guard;
        bool resetClock = true;
        std::string label;
    };

    StateId addState(std::string name, std::optional<double> maxClock = std::nullopt);
    TransitionId addTransition(TransitionDef def);

    void setInitialState(StateId state, double initialClock = 0.0);
    void forceState(StateId target, bool resetClock = true);

    StateId currentState() const noexcept { return currentState_; }
    const std::string& currentStateName() const;
    double clock() const noexcept { return clock_; }

    std::optional<double> timeToInvariantBound() const;
    // Avance l'horloge de dt et franchit les transitions activées (avec remise à zéro).
    void advance(double dt);
    bool tryStep();

private:
    std::vector<StateDef> states_;
    std::vector<TransitionDef> transitions_;
    StateId currentState_ = 0;
    double clock_ = 0.0;
};

} // namespace math
