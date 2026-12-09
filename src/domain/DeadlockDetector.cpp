#include "DeadlockDetector.hpp"
#include "RingIndex.hpp"
#include "graph/DirectedGraph.hpp"

#include <vector>

namespace domain {

namespace {

bool anyVehicleProgressPossible(const RoundaboutConfig& config,
                                const RoundaboutNet& net,
                                const AdmissionPolicy& policy) {
    const int n = config.branchCount;
    const RingIndex ring(n);
    const auto& m = net.petri.marking();

    for (int j = 0; j < n; ++j) {
        const auto sj = static_cast<std::size_t>(j);
        if (!m[net.xPlaces[sj]].empty() || !m[net.yPlaces[sj]].empty() ||
            !m[net.pPlaces[sj]].empty()) {
            return true;
        }
        if (!m[net.sPlaces[sj]].empty() && !m[net.cPlaces[sj]].empty()) {
            return true;
        }
        if (!m[net.aPlaces[sj]].empty()) {
            const auto& head = m[net.aPlaces[sj]].front().color;
            const int next = ring.next(j);
            const auto sNext = static_cast<std::size_t>(next);
            if (head.destination == next && !m[net.sLibPlaces[sNext]].empty()) {
                return true;
            }
            if (head.destination != next && !m[net.aLibPlaces[sNext]].empty()) {
                return true;
            }
        }
        // En supposant les feux favorables, une entrée en file peut franchir t_eng si admise.
        if (!m[net.qPlaces[sj]].empty() && !m[net.cPlaces[sj]].empty() &&
            !m[net.aLibPlaces[sj]].empty()) {
            const auto& cand = m[net.qPlaces[sj]].front().color;
            if (cand.category == VehicleCategory::Emergency ||
                policy.mode() == AdmissionMode::NoRegulation) {
                return true;
            }
            // Vérifie la priorité à l'anneau et l'avis de la politique d'admission.
            const int prev = ring.prev(j);
            bool ringOk = true;
            for (const auto& w : m[net.aPlaces[static_cast<std::size_t>(prev)]]) {
                if (w.color.destination != j) {
                    ringOk = false;
                    break;
                }
            }
            if (ringOk) {
                std::vector<int> freeSlots;
                std::vector<RingVehicleView> ringVehicles;
                for (int k = 0; k < n; ++k) {
                    const auto sk = static_cast<std::size_t>(k);
                    freeSlots.push_back(static_cast<int>(m[net.aLibPlaces[sk]].size()));
                    for (const auto& tok : m[net.aPlaces[sk]]) {
                        ringVehicles.push_back({tok.color.origin, tok.color.destination, k, tok.color.category});
                    }
                }
                int norCr = 0;
                int urgCr = 0;
                for (const auto& c : m[net.crPlace]) {
                    if (c.color.category == VehicleCategory::Emergency) ++urgCr;
                    else ++norCr;
                }
                const AdmissionContext ctx{config, cand, norCr, urgCr, freeSlots, ringVehicles};
                if (policy.evaluate(ctx).allowed) {
                    return true;
                }
            }
        }
    }
    return false;
}

int countActiveVehicles(const RoundaboutConfig& config, const RoundaboutNet& net) {
    const auto& m = net.petri.marking();
    int total = 0;
    for (int j = 0; j < config.branchCount; ++j) {
        const auto sj = static_cast<std::size_t>(j);
        total += static_cast<int>(m[net.qPlaces[sj]].size() + m[net.aPlaces[sj]].size() +
                                  m[net.sPlaces[sj]].size() + m[net.yPlaces[sj]].size());
    }
    return total;
}

} // namespace

DeadlockReport DeadlockDetector::detect(const RoundaboutConfig& config,
                                        const RoundaboutNet& net,
                                        const AdmissionPolicy& policy) {
    DeadlockReport report;
    const int n = config.branchCount;
    const RingIndex ring(n);
    const auto& m = net.petri.marking();

    // Construction du graphe d'allocation (arcs 0..n-1, véhicules sur l'anneau n..n+m-1).
    struct RingNode {
        int vehicleId = 0;
        int arc = 0;
        int dest = 0;
    };
    std::vector<RingNode> ringNodes;
    for (int k = 0; k < n; ++k) {
        for (const auto& tok : m[net.aPlaces[static_cast<std::size_t>(k)]]) {
            ringNodes.push_back(RingNode{tok.color.vehicleId, k, tok.color.destination});
        }
    }

    math::DirectedGraph graph(static_cast<std::size_t>(n) + ringNodes.size());
    for (std::size_t i = 0; i < ringNodes.size(); ++i) {
        const auto& rn = ringNodes[i];
        const std::size_t vNode = static_cast<std::size_t>(n) + i;
        graph.addEdge(static_cast<std::size_t>(rn.arc), vNode);

        const int next = ring.next(rn.arc);
        if (rn.dest != next && m[net.aLibPlaces[static_cast<std::size_t>(next)]].empty()) {
            graph.addEdge(vNode, static_cast<std::size_t>(next));
        }
    }

    const auto cycle = graph.findCycle();
    if (cycle.has_value()) {
        for (const std::size_t node : *cycle) {
            if (node < static_cast<std::size_t>(n)) {
                report.cycleArcIndices.push_back(static_cast<int>(node));
            } else {
                report.cycleVehicleIds.push_back(ringNodes[node - static_cast<std::size_t>(n)].vehicleId);
            }
        }
    }

    const int active = countActiveVehicles(config, net);
    const bool netDeadlocked = (active > 0) && !anyVehicleProgressPossible(config, net, policy);

    if (netDeadlocked && !report.cycleVehicleIds.empty()) {
        report.detected = true;
        report.reason = "Circuit d'attente sur l'anneau sature (Coffman 1-4)";
    } else if (netDeadlocked) {
        report.detected = true;
        report.reason = "Marquage bloque sans transition franchissable";
    }
    return report;
}

} // namespace domain
