#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace math {

// Réseau de Petri Place/Transition (Définition 1, §3.2).
class PetriNet {
public:
    using PlaceId = std::size_t;
    using TransitionId = std::size_t;
    using Marking = std::vector<int>;
    using Matrix = std::vector<std::vector<int>>;

    PlaceId addPlace(std::string name, int initialTokens = 0);
    TransitionId addTransition(std::string name);

    void setPre(PlaceId place, TransitionId transition, int weight);
    void setPost(PlaceId place, TransitionId transition, int weight);

    std::size_t placeCount() const noexcept { return placeNames_.size(); }
    std::size_t transitionCount() const noexcept { return transitionNames_.size(); }
    const std::string& placeName(PlaceId place) const;
    const std::string& transitionName(TransitionId transition) const;

    const Marking& initialMarking() const noexcept { return initialMarking_; }
    int pre(PlaceId place, TransitionId transition) const;
    int post(PlaceId place, TransitionId transition) const;

    // M >= Pre(., t)
    bool isEnabled(TransitionId transition, const Marking& marking) const;
    // M' = M - Pre(., t) + Post(., t)
    Marking fire(TransitionId transition, const Marking& marking) const;

    // Matrice d'incidence C = Post - Pre (dimensions |P| x |T|).
    Matrix incidenceMatrix() const;
    // Équation d'état (1) : M = M0 + C * sigma.
    Marking stateEquation(const std::vector<int>& firingVector) const;
    bool verifyStateEquation(const Marking& marking, const std::vector<int>& firingVector) const;

    // P-invariant : y^T * C = 0.
    bool isPInvariant(const std::vector<int>& weights) const;
    int evaluateLinearForm(const std::vector<int>& weights, const Marking& marking) const;

private:
    std::vector<std::string> placeNames_;
    std::vector<std::string> transitionNames_;
    Marking initialMarking_;
    Matrix pre_;
    Matrix post_;
};

} // namespace math
