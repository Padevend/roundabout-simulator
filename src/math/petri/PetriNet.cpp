#include "PetriNet.hpp"

#include <stdexcept>
#include <utility>

namespace math {

PetriNet::PlaceId PetriNet::addPlace(std::string name, int initialTokens) {
    if (initialTokens < 0) {
        throw std::invalid_argument("Le marquage initial doit être positif ou nul.");
    }
    const PlaceId id = placeNames_.size();
    placeNames_.push_back(std::move(name));
    initialMarking_.push_back(initialTokens);
    pre_.emplace_back(transitionNames_.size(), 0);
    post_.emplace_back(transitionNames_.size(), 0);
    return id;
}

PetriNet::TransitionId PetriNet::addTransition(std::string name) {
    const TransitionId id = transitionNames_.size();
    transitionNames_.push_back(std::move(name));
    for (auto& row : pre_) {
        row.push_back(0);
    }
    for (auto& row : post_) {
        row.push_back(0);
    }
    return id;
}

void PetriNet::setPre(PlaceId place, TransitionId transition, int weight) {
    if (weight < 0) {
        throw std::invalid_argument("Poids d'arc négatif interdit.");
    }
    pre_.at(place).at(transition) = weight;
}

void PetriNet::setPost(PlaceId place, TransitionId transition, int weight) {
    if (weight < 0) {
        throw std::invalid_argument("Poids d'arc négatif interdit.");
    }
    post_.at(place).at(transition) = weight;
}

const std::string& PetriNet::placeName(PlaceId place) const {
    return placeNames_.at(place);
}

const std::string& PetriNet::transitionName(TransitionId transition) const {
    return transitionNames_.at(transition);
}

int PetriNet::pre(PlaceId place, TransitionId transition) const {
    return pre_.at(place).at(transition);
}

int PetriNet::post(PlaceId place, TransitionId transition) const {
    return post_.at(place).at(transition);
}

bool PetriNet::isEnabled(TransitionId transition, const Marking& marking) const {
    if (marking.size() != placeCount()) {
        throw std::invalid_argument("Dimension du marquage invalide.");
    }
    for (PlaceId p = 0; p < placeCount(); ++p) {
        if (marking[p] < pre_[p].at(transition)) {
            return false;
        }
    }
    return true;
}

PetriNet::Marking PetriNet::fire(TransitionId transition, const Marking& marking) const {
    if (!isEnabled(transition, marking)) {
        throw std::logic_error("Transition non franchissable.");
    }
    Marking next = marking;
    for (PlaceId p = 0; p < placeCount(); ++p) {
        next[p] = marking[p] - pre_[p][transition] + post_[p][transition];
    }
    return next;
}

PetriNet::Matrix PetriNet::incidenceMatrix() const {
    Matrix c(placeCount(), std::vector<int>(transitionCount(), 0));
    for (PlaceId p = 0; p < placeCount(); ++p) {
        for (TransitionId t = 0; t < transitionCount(); ++t) {
            c[p][t] = post_[p][t] - pre_[p][t];
        }
    }
    return c;
}

PetriNet::Marking PetriNet::stateEquation(const std::vector<int>& firingVector) const {
    if (firingVector.size() != transitionCount()) {
        throw std::invalid_argument("Dimension du vecteur de franchissement invalide.");
    }
    const Matrix c = incidenceMatrix();
    Marking result = initialMarking_;
    for (PlaceId p = 0; p < placeCount(); ++p) {
        for (TransitionId t = 0; t < transitionCount(); ++t) {
            result[p] += c[p][t] * firingVector[t];
        }
    }
    return result;
}

bool PetriNet::verifyStateEquation(const Marking& marking,
                                   const std::vector<int>& firingVector) const {
    return marking == stateEquation(firingVector);
}

bool PetriNet::isPInvariant(const std::vector<int>& weights) const {
    if (weights.size() != placeCount()) {
        throw std::invalid_argument("Dimension du vecteur de poids invalide.");
    }
    const Matrix c = incidenceMatrix();
    for (TransitionId t = 0; t < transitionCount(); ++t) {
        int sum = 0;
        for (PlaceId p = 0; p < placeCount(); ++p) {
            sum += weights[p] * c[p][t];
        }
        if (sum != 0) {
            return false;
        }
    }
    return true;
}

int PetriNet::evaluateLinearForm(const std::vector<int>& weights, const Marking& marking) const {
    if (weights.size() != placeCount() || marking.size() != placeCount()) {
        throw std::invalid_argument("Dimension invalide pour le produit scalaire.");
    }
    int sum = 0;
    for (PlaceId p = 0; p < placeCount(); ++p) {
        sum += weights[p] * marking[p];
    }
    return sum;
}

} // namespace math
