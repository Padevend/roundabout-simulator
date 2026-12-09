#pragma once

#include "AdmissionPolicy.hpp"
#include "Entities.hpp"
#include "RoundaboutConfig.hpp"
#include "TrafficLightCycle.hpp"
#include "petri/TimedColoredPetriNet.hpp"

#include <functional>
#include <vector>

namespace domain {

struct RoundaboutNet {
    math::TimedColoredPetriNet<VehicleToken> petri;

    std::vector<std::size_t> qPlaces;
    std::vector<std::size_t> cPlaces;
    std::vector<std::size_t> xPlaces;
    std::vector<std::size_t> yPlaces;
    std::vector<std::size_t> aPlaces;
    std::vector<std::size_t> aLibPlaces;
    std::vector<std::size_t> sPlaces;
    std::vector<std::size_t> sLibPlaces;
    std::vector<std::size_t> wPlaces;
    std::vector<std::size_t> pPlaces;
    std::vector<std::size_t> fPlaces;
    std::vector<std::size_t> gPlaces;
    std::vector<std::size_t> uPlaces;
    std::size_t crPlace = 0;

    std::vector<std::size_t> tEngNor;
    std::vector<std::size_t> tEngUrg;
    std::vector<std::size_t> tLib;
    std::vector<std::size_t> tAdv;
    std::vector<std::size_t> tSor;
    std::vector<std::size_t> tTrv;
    std::vector<std::size_t> tFin;
    std::vector<std::size_t> tDep;
    std::vector<std::size_t> tArr;
};

// Construit le réseau de Petri coloré temporisé pour tout n >= 3 par boucles sur 0..n-1.
class RoundaboutBuilder {
public:
    using PolicyProvider = std::function<const AdmissionPolicy&()>;
    using LightsProvider = std::function<const std::vector<TrafficLightCycle>&()>;

    static RoundaboutNet build(const RoundaboutConfig& config,
                               PolicyProvider policyProvider,
                               LightsProvider lightsProvider);
};

} // namespace domain
