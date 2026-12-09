#pragma once

#include "AdmissionPolicy.hpp"
#include "Entities.hpp"
#include "RoundaboutBuilder.hpp"
#include "RoundaboutConfig.hpp"

namespace domain {

// Détecteur d'interblocage selon la définition du §6.3 et le graphe d'allocation (Fig. 4).
class DeadlockDetector {
public:
    static DeadlockReport detect(const RoundaboutConfig& config,
                                 const RoundaboutNet& net,
                                 const AdmissionPolicy& policy);
};

} // namespace domain
