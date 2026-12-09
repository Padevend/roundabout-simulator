#include "Entities.hpp"
#include "RingIndex.hpp"
#include "RoundaboutConfig.hpp"
#include "Simulation.hpp"
#include "petri/PetriNet.hpp"
#include "verification/StateSpaceExplorer.hpp"

#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(std::string("Echec assertion domain : ") + message);
    }
}

void testRandomExecutionsAllBranchCounts() {
    const std::vector<int> branchCounts = {3, 4, 5, 6, 8, 12};
    for (const int n : branchCounts) {
        domain::RoundaboutConfig cfg;
        cfg.branchCount = n;
        cfg.arcCapacity = 1;
        cfg.exitStorageCapacity = 1;
        cfg.reservedEmergencyCredits = 1;
        cfg.rngSeed = static_cast<unsigned int>(100 + n);

        domain::Simulation sim(cfg, domain::AdmissionMode::CreditRegulation);

        // Ajoute vehicules et pietons aleatoires sur 120 secondes par pas de 0.5 s.
        for (int step = 0; step < 240; ++step) {
            if (step % 5 == 0) {
                sim.addRandomVehicles(2);
            }
            if (step % 17 == 0) {
                sim.addPedestrians(step % n, 2);
            }
            if (step == 60) {
                sim.spawnEmergency(0, n / 2, domain::EmergencyKind::Ambulance);
            }
            sim.advance(0.5);

            const auto& inv = sim.lastInvariants();
            require(inv.allOk(), "Invariants I1-I3, Th.1 et S3 doivent tenir a chaque pas");
            require(!sim.lastDeadlock().detected, "Aucun interblocage permis en mode credits");
        }
    }
}

void testBankerModePreventingDeadlock() {
    domain::RoundaboutConfig cfg;
    cfg.branchCount = 4;
    cfg.arcCapacity = 1;
    cfg.exitStorageCapacity = 1;

    domain::Simulation sim(cfg, domain::AdmissionMode::BankerRegulation);
    // 4 vehicules voulant faire 2 arcs chacun (comme scenario A) -> le banquier refuse le 4e.
    sim.addVehicle(0, 2);
    sim.addVehicle(1, 3);
    sim.addVehicle(2, 0);
    sim.addVehicle(3, 1);

    sim.advance(6.0);
    require(!sim.lastDeadlock().detected, "Le mode banquier doit eviter l'interblocage");
    require(sim.bankerSafeAdvice(), "L'etat apres refus par le banquier reste sur");

    sim.advance(20.0);
    require(sim.exitedVehicleCount() == 4, "Tous les vehicules doivent finir par sortir en mode banquier");
}

void testExhaustiveVerificationN3K1() {
    // Modele P/T exhaustif pour n = 3, K = 1, kappa = 1, Cr = nK - 1 = 2.
    // Chaque vehicule entre sur un arc i, avance vers (i+1)%3, puis sort (trajet l=2).
    // On inclut aussi les passages pietons C_j partages avec X_j, Y_j, P_j (Fig. 2).
    constexpr int n = 3;
    math::PetriNet net;
    const auto pCr = net.addPlace("Cr", n - 1);

    std::vector<math::PetriNet::PlaceId> x(n), y(n), c(n), p(n);
    std::vector<math::PetriNet::PlaceId> aIn(n), aOut(n), aLib(n), s(n), sLib(n);

    for (int j = 0; j < n; ++j) {
        const auto sj = static_cast<std::size_t>(j);
        const std::string idx = std::to_string(j);
        c[sj] = net.addPlace("C_" + idx, 1);
        x[sj] = net.addPlace("X_" + idx, 0);
        y[sj] = net.addPlace("Y_" + idx, 0);
        p[sj] = net.addPlace("P_" + idx, 0);
        aIn[sj] = net.addPlace("A_in_" + idx, 0);
        aOut[sj] = net.addPlace("A_out_" + idx, 0);
        aLib[sj] = net.addPlace("Alib_" + idx, 1);
        s[sj] = net.addPlace("S_" + idx, 0);
        sLib[sj] = net.addPlace("Slib_" + idx, 1);
    }

    for (int j = 0; j < n; ++j) {
        const auto sj = static_cast<std::size_t>(j);
        const auto sNext = static_cast<std::size_t>((j + 1) % n);
        const std::string idx = std::to_string(j);

        // t_eng : C_j + Alib_j + Cr -> X_j + A_in_j
        const auto tEng = net.addTransition("t_eng_" + idx);
        net.setPre(c[sj], tEng, 1);
        net.setPre(aLib[sj], tEng, 1);
        net.setPre(pCr, tEng, 1);
        net.setPost(x[sj], tEng, 1);
        net.setPost(aIn[sj], tEng, 1);

        // t_lib : X_j -> C_j
        const auto tLib = net.addTransition("t_lib_" + idx);
        net.setPre(x[sj], tLib, 1);
        net.setPost(c[sj], tLib, 1);

        // t_adv : A_in_j + Alib_{j+1} -> A_out_{j+1} + Alib_j
        const auto tAdv = net.addTransition("t_adv_" + idx);
        net.setPre(aIn[sj], tAdv, 1);
        net.setPre(aLib[sNext], tAdv, 1);
        net.setPost(aOut[sNext], tAdv, 1);
        net.setPost(aLib[sj], tAdv, 1);

        // t_sor : A_out_j + Slib_j -> S_j + Alib_j + Cr
        const auto tSor = net.addTransition("t_sor_" + idx);
        net.setPre(aOut[sj], tSor, 1);
        net.setPre(sLib[sj], tSor, 1);
        net.setPost(s[sj], tSor, 1);
        net.setPost(aLib[sj], tSor, 1);
        net.setPost(pCr, tSor, 1);

        // t_trv : S_j + C_j -> Y_j + Slib_j
        const auto tTrv = net.addTransition("t_trv_" + idx);
        net.setPre(s[sj], tTrv, 1);
        net.setPre(c[sj], tTrv, 1);
        net.setPost(y[sj], tTrv, 1);
        net.setPost(sLib[sj], tTrv, 1);

        // t_fin : Y_j -> C_j
        const auto tFin = net.addTransition("t_fin_" + idx);
        net.setPre(y[sj], tFin, 1);
        net.setPost(c[sj], tFin, 1);

        // t_dep / t_arr : C_j <-> P_j
        const auto tDep = net.addTransition("t_dep_" + idx);
        net.setPre(c[sj], tDep, 1);
        net.setPost(p[sj], tDep, 1);

        const auto tArr = net.addTransition("t_arr_" + idx);
        net.setPre(p[sj], tArr, 1);
        net.setPost(c[sj], tArr, 1);
    }

    math::ExplorationOptions opts;
    opts.maxStates = 150000;
    opts.invariant = [&](const math::PetriNet::Marking& m) {
        int ringSum = 0;
        for (int j = 0; j < n; ++j) {
            const auto sj = static_cast<std::size_t>(j);
            const int aCount = m[aIn[sj]] + m[aOut[sj]];
            if (aCount + m[aLib[sj]] != 1) return false;
            if (m[s[sj]] + m[sLib[sj]] != 1) return false;
            if (m[c[sj]] + m[x[sj]] + m[y[sj]] + m[p[sj]] != 1) return false;
            ringSum += aCount;
        }
        return (m[pCr] + ringSum == n - 1) && (ringSum <= n - 1);
    };

    const auto report = math::StateSpaceExplorer::explore(net, opts);
    require(!report.limitReached, "Exploration BFS complete pour n=3, K=1");
    require(!report.invariantViolated, "Invariants I1-I3 respectes sur tout l'espace d'etats");
    require(report.deadlockMarkings.empty(), "Aucun interblocage atteignable pour n=3, K=1");
    std::cout << "[OK] Exploration exhaustive n=3, K=1 : "
              << report.statesExplored << " etats explores, 0 interblocage.\n";
}

} // namespace

void runDomainTests() {
    testRandomExecutionsAllBranchCounts();
    testBankerModePreventingDeadlock();
    testExhaustiveVerificationN3K1();
    std::cout << "[OK] Tests domain/ et verification/ reussis.\n";
}
