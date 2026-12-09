#pragma once

#include "Entities.hpp"
#include "RoundaboutBuilder.hpp"
#include "RoundaboutConfig.hpp"
#include "TrafficLightCycle.hpp"

#include <vector>

namespace domain {

// Vérifie les invariants structurels I1–I3, le théorème 1 et S3 (§3.4, §6.3).
class InvariantChecker {
public:
    static InvariantReport check(const RoundaboutConfig& config,
                                 const RoundaboutNet& net,
                                 const std::vector<TrafficLightCycle>& lights,
                                 AdmissionMode mode);
};

} // namespace domain
