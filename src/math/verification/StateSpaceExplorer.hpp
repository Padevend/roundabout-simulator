#pragma once

#include "petri/PetriNet.hpp"

#include <cstddef>
#include <functional>
#include <vector>

namespace math {

struct ExplorationOptions {
    std::size_t maxStates = 100000;
    // Transitions ignorées pour la détection d'interblocage (ex. : arrivées externes).
    std::vector<PetriNet::TransitionId> ignoredForDeadlock;
    // Prédicat optionnel : un marquage n'est considéré en blocage que s'il satisfait ce prédicat.
    std::function<bool(const PetriNet::Marking&)> deadlockRelevant;
    // Invariant optionnel à vérifier sur chaque marquage atteignable.
    std::function<bool(const PetriNet::Marking&)> invariant;
};

struct ExplorationReport {
    std::size_t statesExplored = 0;
    std::size_t edgesExplored = 0;
    bool limitReached = false;
    bool invariantViolated = false;
    std::vector<PetriNet::Marking> deadlockMarkings;
};

// Explorateur d'espace d'états borné (BFS) pour vérifier l'absence d'interblocage (§9).
class StateSpaceExplorer {
public:
    static ExplorationReport explore(const PetriNet& net,
                                     const ExplorationOptions& options = ExplorationOptions{});
};

} // namespace math
