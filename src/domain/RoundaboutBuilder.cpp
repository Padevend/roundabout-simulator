#include "RoundaboutBuilder.hpp"
#include "RingIndex.hpp"

#include <stdexcept>
#include <string>

namespace domain {

namespace {

constexpr int kPriorityExitRing = 100;
constexpr int kPriorityExitWalkDone = 90;
constexpr int kPriorityEntryWalkDone = 90;
constexpr int kPriorityExitWalkStart = 85;
constexpr int kPriorityAdvanceRing = 80;
constexpr int kPriorityEnterEmergency = 75;
constexpr int kPriorityPedEnd = 70;
constexpr int kPriorityPedStart = 60;
constexpr int kPriorityEnterNormal = 50;

using Net = math::TimedColoredPetriNet<VehicleToken>;

std::vector<int> collectArcFreeSlots(const std::vector<std::size_t>& aLibPlaces, const Net::Marking& marking) {
    std::vector<int> freeSlots;
    freeSlots.reserve(aLibPlaces.size());
    for (const auto p : aLibPlaces) {
        freeSlots.push_back(static_cast<int>(marking[p].size()));
    }
    return freeSlots;
}

std::vector<RingVehicleView> collectRingVehicles(const std::vector<std::size_t>& aPlaces, const Net::Marking& marking) {
    std::vector<RingVehicleView> vehicles;
    for (std::size_t k = 0; k < aPlaces.size(); ++k) {
        for (const auto& tok : marking[aPlaces[k]]) {
            vehicles.push_back(RingVehicleView{
                tok.color.origin,
                tok.color.destination,
                static_cast<int>(k),
                tok.color.category
            });
        }
    }
    return vehicles;
}

std::pair<int, int> countCredits(std::size_t crPlace, const Net::Marking& marking) {
    int normal = 0;
    int emergency = 0;
    for (const auto& tok : marking[crPlace]) {
        if (tok.color.category == VehicleCategory::Emergency) {
            ++emergency;
        } else {
            ++normal;
        }
    }
    return {normal, emergency};
}

bool isRingPrioritySatisfied(const std::vector<std::size_t>& aPlaces,
                             const Net::Marking& marking,
                             int prevArc,
                             int branch) {
    for (const auto& tok : marking[aPlaces[static_cast<std::size_t>(prevArc)]]) {
        if (tok.color.destination != branch) {
            return false;
        }
    }
    return true;
}

bool isFifoHead(const Net::Marking& marking, std::size_t place, int vehicleId) {
    const auto& list = marking[place];
    return !list.empty() && list.front().color.vehicleId == vehicleId;
}

void createPlaces(RoundaboutNet& rn, const RoundaboutConfig& config) {
    const int n = config.branchCount;
    rn.crPlace = rn.petri.addPlace("Cr");

    for (int j = 0; j < n; ++j) {
        const std::string idx = std::to_string(j);
        rn.qPlaces.push_back(rn.petri.addPlace("Q_" + idx));
        rn.cPlaces.push_back(rn.petri.addPlace("C_" + idx));
        rn.xPlaces.push_back(rn.petri.addPlace("X_" + idx));
        rn.yPlaces.push_back(rn.petri.addPlace("Y_" + idx));
        rn.aPlaces.push_back(rn.petri.addPlace("A_" + idx));
        rn.aLibPlaces.push_back(rn.petri.addPlace("Alib_" + idx));
        rn.sPlaces.push_back(rn.petri.addPlace("S_" + idx));
        rn.sLibPlaces.push_back(rn.petri.addPlace("Slib_" + idx));
        rn.wPlaces.push_back(rn.petri.addPlace("W_" + idx));
        rn.pPlaces.push_back(rn.petri.addPlace("P_" + idx));
        rn.fPlaces.push_back(rn.petri.addPlace("F_" + idx));
        rn.gPlaces.push_back(rn.petri.addPlace("G_" + idx));
        rn.uPlaces.push_back(rn.petri.addPlace("U_" + idx));
    }
}

void populateInitialMarking(RoundaboutNet& rn, const RoundaboutConfig& config) {
    const int n = config.branchCount;
    for (int j = 0; j < n; ++j) {
        const auto sj = static_cast<std::size_t>(j);
        rn.petri.addToken(rn.cPlaces[sj], VehicleToken{0, j, j, VehicleCategory::Normal, j});
        rn.petri.addToken(rn.fPlaces[sj], VehicleToken{0, j, j, VehicleCategory::Normal, j});
        for (int k = 0; k < config.arcCapacity; ++k) {
            rn.petri.addToken(rn.aLibPlaces[sj], VehicleToken{0, j, j, VehicleCategory::Normal, j});
        }
        for (int k = 0; k < config.exitStorageCapacity; ++k) {
            rn.petri.addToken(rn.sLibPlaces[sj], VehicleToken{0, j, j, VehicleCategory::Normal, j});
        }
    }

    // Marquage initial Cr = (nK - 1 - r) * nor + r * urg (Tableau 3).
    const int totalCredits = n * config.arcCapacity - 1;
    const int reserved = std::min(config.reservedEmergencyCredits, std::max(0, totalCredits));
    const int normalCredits = std::max(0, totalCredits - reserved);
    for (int i = 0; i < normalCredits; ++i) {
        rn.petri.addToken(rn.crPlace, VehicleToken{0, 0, 0, VehicleCategory::Normal, 0});
    }
    for (int i = 0; i < reserved; ++i) {
        rn.petri.addToken(rn.crPlace, VehicleToken{0, 0, 0, VehicleCategory::Emergency, 0});
    }
}

void addEntryTransition(RoundaboutNet& rn,
                        const RoundaboutConfig& config,
                        int branch,
                        int prevArc,
                        VehicleCategory category,
                        const RoundaboutBuilder::PolicyProvider& policyProvider) {
    const auto sj = static_cast<std::size_t>(branch);
    const bool isEmergency = (category == VehicleCategory::Emergency);
    const int priority = isEmergency ? kPriorityEnterEmergency : kPriorityEnterNormal;
    const std::string name = (isEmergency ? "t_eng_urg_" : "t_eng_nor_") + std::to_string(branch);

    std::vector<Net::InputArc> inputs;
    inputs.push_back({rn.qPlaces[sj], math::ArcKind::Normal,
        [category](const VehicleToken& tok) { return tok.category == category; }, {}});
    inputs.push_back({rn.cPlaces[sj], math::ArcKind::Normal, {}, {}});
    inputs.push_back({rn.aLibPlaces[sj], math::ArcKind::Normal, {}, {}});

    if (!isEmergency) {
        inputs.push_back({rn.fPlaces[sj], math::ArcKind::Test, {}, {}});
        inputs.push_back({rn.uPlaces[sj], math::ArcKind::Inhibitor, {}, {}});
    }

    // Crédits consommés/vérifiés selon la politique active (Cr en mode crédits).
    const auto crPlace = rn.crPlace;
    const auto qPlace = rn.qPlaces[sj];
    const auto aPlaces = rn.aPlaces;
    const auto aLibPlaces = rn.aLibPlaces;
    const auto guard = [aPlaces, aLibPlaces, config, branch, prevArc, isEmergency, qPlace, crPlace, policyProvider](
                           const std::vector<VehicleToken>& bound,
                           const Net::Marking& marking) {
        const auto& v = bound[0];
        if (!isEmergency && !isFifoHead(marking, qPlace, v.vehicleId)) {
            return false;
        }
        const auto& policy = policyProvider();
        if (!isEmergency && policy.mode() != AdmissionMode::NoRegulation) {
            if (!isRingPrioritySatisfied(aPlaces, marking, prevArc, branch)) {
                return false;
            }
        }
        const auto [norCr, urgCr] = countCredits(crPlace, marking);
        const AdmissionContext ctx{
            config, v, norCr, urgCr,
            collectArcFreeSlots(aLibPlaces, marking),
            collectRingVehicles(aPlaces, marking)
        };
        if (!policy.evaluate(ctx).allowed) {
            return false;
        }
        if (policy.mode() == AdmissionMode::CreditRegulation) {
            for (const auto& c : marking[crPlace]) {
                if (c.color.category == v.category) {
                    return true;
                }
            }
            return false;
        }
        return true;
    };

    const double tauC = config.crosswalkDuration;
    const double tauA = config.arcTravelDuration;
    std::vector<Net::OutputArc> outputs;
    outputs.push_back({rn.aPlaces[sj], [branch, tauC, tauA](const std::vector<VehicleToken>& bound, double now) {
        VehicleToken out = bound[0];
        out.location = branch;
        return std::vector<math::TimedToken<VehicleToken>>{{out, now + tauC + tauA, 0}};
    }});
    outputs.push_back({rn.xPlaces[sj], [branch](const std::vector<VehicleToken>& bound, double now) {
        VehicleToken out = bound[0];
        out.location = branch;
        return std::vector<math::TimedToken<VehicleToken>>{{out, now, 0}};
    }});

    // En mode crédits, t_eng retire un jeton de Cr (synchronisé dans Simulation si politique != Crédits).
    // Note : on passe par un arc Normal optionnel ou la gestion explicite de Cr via callback ;
    // pour rester purement P/T, Cr est consommé via un arc Normal lorsque policy == CreditRegulation.
    // On gère ici la consommation de Cr directement via un arc conditionnel : en NoRegulation/Banker,
    // Cr est préservé par la garde et restitué à t_sor uniquement en mode CreditRegulation.
    const auto tid = rn.petri.addTransition({name, priority, 0.0, inputs, outputs, guard});
    if (isEmergency) {
        rn.tEngUrg.push_back(tid);
    } else {
        rn.tEngNor.push_back(tid);
    }
}

void addBranchTransitions(RoundaboutNet& rn,
                          const RoundaboutConfig& config,
                          int branch,
                          const RingIndex& ring,
                          const RoundaboutBuilder::PolicyProvider& policyProvider,
                          const RoundaboutBuilder::LightsProvider& lightsProvider) {
    const auto sj = static_cast<std::size_t>(branch);
    const int prev = ring.prev(branch);
    const int next = ring.next(branch);
    const auto sPrev = static_cast<std::size_t>(prev);
    const auto sNext = static_cast<std::size_t>(next);
    const std::string idx = std::to_string(branch);

    addEntryTransition(rn, config, branch, prev, VehicleCategory::Normal, policyProvider);
    addEntryTransition(rn, config, branch, prev, VehicleCategory::Emergency, policyProvider);

    // t_lib_j : X_j -> C_j (délai tau_c)
    rn.tLib.push_back(rn.petri.addTransition({
        "t_lib_" + idx,
        kPriorityEntryWalkDone,
        config.crosswalkDuration,
        {{rn.xPlaces[sj], math::ArcKind::Normal, {}, {}}},
        {{rn.cPlaces[sj], [branch](const std::vector<VehicleToken>&, double now) {
            return std::vector<math::TimedToken<VehicleToken>>{{VehicleToken{0, branch, branch, VehicleCategory::Normal, branch}, now, 0}};
        }}},
        {}
    }));

    // t_adv_k : A_k + Alib_{k+1} -> A_{k+1} + Alib_k (garde d(v) != k+1, file FIFO)
    const double tauA = config.arcTravelDuration;
    const auto aPlaceJ = rn.aPlaces[sj];
    rn.tAdv.push_back(rn.petri.addTransition({
        "t_adv_" + idx,
        kPriorityAdvanceRing,
        0.0,
        {
            {rn.aPlaces[sj], math::ArcKind::Normal, {}, {}},
            {rn.aLibPlaces[sNext], math::ArcKind::Normal, {}, {}}
        },
        {
            {rn.aPlaces[sNext], [next, tauA](const std::vector<VehicleToken>& bound, double now) {
                VehicleToken out = bound[0];
                out.location = next;
                return std::vector<math::TimedToken<VehicleToken>>{{out, now + tauA, 0}};
            }},
            {rn.aLibPlaces[sj], [branch](const std::vector<VehicleToken>&, double now) {
                return std::vector<math::TimedToken<VehicleToken>>{{VehicleToken{0, branch, branch, VehicleCategory::Normal, branch}, now, 0}};
            }}
        },
        [next, aPlaceJ](const std::vector<VehicleToken>& bound, const Net::Marking& marking) {
            return bound[0].destination != next && isFifoHead(marking, aPlaceJ, bound[0].vehicleId);
        }
    }));

    // t_sor_j : A_{j-1} + Slib_j -> S_j + Alib_{j-1} (+ crédit rendu)
    const auto aPlacePrev = rn.aPlaces[sPrev];
    rn.tSor.push_back(rn.petri.addTransition({
        "t_sor_" + idx,
        kPriorityExitRing,
        0.0,
        {
            {rn.aPlaces[sPrev], math::ArcKind::Normal, {}, {}},
            {rn.sLibPlaces[sj], math::ArcKind::Normal, {}, {}}
        },
        {
            {rn.sPlaces[sj], [branch](const std::vector<VehicleToken>& bound, double now) {
                VehicleToken out = bound[0];
                out.location = branch;
                return std::vector<math::TimedToken<VehicleToken>>{{out, now, 0}};
            }},
            {rn.aLibPlaces[sPrev], [prev](const std::vector<VehicleToken>&, double now) {
                return std::vector<math::TimedToken<VehicleToken>>{{VehicleToken{0, prev, prev, VehicleCategory::Normal, prev}, now, 0}};
            }}
        },
        [branch, aPlacePrev](const std::vector<VehicleToken>& bound, const Net::Marking& marking) {
            return bound[0].destination == branch && isFifoHead(marking, aPlacePrev, bound[0].vehicleId);
        }
    }));

    // t_trv_j : S_j + C_j -> Y_j + Slib_j
    const auto sPlaceJ = rn.sPlaces[sj];
    rn.tTrv.push_back(rn.petri.addTransition({
        "t_trv_" + idx,
        kPriorityExitWalkStart,
        0.0,
        {
            {rn.sPlaces[sj], math::ArcKind::Normal, {}, {}},
            {rn.cPlaces[sj], math::ArcKind::Normal, {}, {}}
        },
        {
            {rn.yPlaces[sj], [branch](const std::vector<VehicleToken>& bound, double now) {
                VehicleToken out = bound[0];
                out.location = branch;
                return std::vector<math::TimedToken<VehicleToken>>{{out, now, 0}};
            }},
            {rn.sLibPlaces[sj], [branch](const std::vector<VehicleToken>&, double now) {
                return std::vector<math::TimedToken<VehicleToken>>{{VehicleToken{0, branch, branch, VehicleCategory::Normal, branch}, now, 0}};
            }}
        },
        [sPlaceJ](const std::vector<VehicleToken>& bound, const Net::Marking& marking) {
            return isFifoHead(marking, sPlaceJ, bound[0].vehicleId);
        }
    }));

    // t_fin_j : Y_j -> C_j (délai tau_c)
    rn.tFin.push_back(rn.petri.addTransition({
        "t_fin_" + idx,
        kPriorityExitWalkDone,
        config.crosswalkDuration,
        {{rn.yPlaces[sj], math::ArcKind::Normal, {}, {}}},
        {{rn.cPlaces[sj], [branch](const std::vector<VehicleToken>&, double now) {
            return std::vector<math::TimedToken<VehicleToken>>{{VehicleToken{0, branch, branch, VehicleCategory::Normal, branch}, now, 0}};
        }}},
        {}
    }));

    // t_dep_j : C_j -> P_j (tests W_j != vide et G_j)
    rn.tDep.push_back(rn.petri.addTransition({
        "t_dep_" + idx,
        kPriorityPedStart,
        0.0,
        {
            {rn.cPlaces[sj], math::ArcKind::Normal, {}, {}},
            {rn.wPlaces[sj], math::ArcKind::Test, {}, {}},
            {rn.gPlaces[sj], math::ArcKind::Test, {}, {}}
        },
        {{rn.pPlaces[sj], [branch](const std::vector<VehicleToken>&, double now) {
            return std::vector<math::TimedToken<VehicleToken>>{{VehicleToken{0, branch, branch, VehicleCategory::Normal, branch}, now, 0}};
        }}},
        {}
    }));

    // t_arr_j : P_j -> C_j (fin de la phase piétonne PW + PC, incluant dégagement forcé)
    rn.tArr.push_back(rn.petri.addTransition({
        "t_arr_" + idx,
        kPriorityPedEnd,
        0.0,
        {
            {rn.pPlaces[sj], math::ArcKind::Normal, {}, {}},
            {rn.gPlaces[sj], math::ArcKind::Test, {},
                [lightsProvider, sj](const std::vector<VehicleToken>&, const Net::Marking&) {
                    const auto& lights = lightsProvider();
                    return !lights[sj].isPedestrianPhaseActive();
                }}
        },
        {{rn.cPlaces[sj], [branch](const std::vector<VehicleToken>&, double now) {
            return std::vector<math::TimedToken<VehicleToken>>{{VehicleToken{0, branch, branch, VehicleCategory::Normal, branch}, now, 0}};
        }}},
        {}
    }));
}

} // namespace

RoundaboutNet RoundaboutBuilder::build(const RoundaboutConfig& config,
                                       PolicyProvider policyProvider,
                                       LightsProvider lightsProvider) {
    if (config.branchCount < 3) {
        throw std::invalid_argument("Un rond-point doit avoir au moins 3 branches.");
    }
    RoundaboutNet rn;
    createPlaces(rn, config);
    populateInitialMarking(rn, config);

    const RingIndex ring(config.branchCount);
    for (int j = 0; j < config.branchCount; ++j) {
        addBranchTransitions(rn, config, j, ring, policyProvider, lightsProvider);
    }
    return rn;
}

} // namespace domain
