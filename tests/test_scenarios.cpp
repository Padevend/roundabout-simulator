#include "Commands.hpp"
#include "Entities.hpp"
#include "RoundaboutConfig.hpp"
#include "Simulation.hpp"
#include "SimulationController.hpp"
#include "SimulationRepository.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(std::string("Echec assertion scenario : ") + message);
    }
}

bool near(double a, double b, double eps = 1e-6) {
    return std::abs(a - b) <= eps;
}

const domain::Vehicle& findVehicle(const domain::Simulation& sim, int id) {
    for (const auto& v : sim.vehicles()) {
        if (v.id == id) return v;
    }
    throw std::runtime_error("Vehicule introuvable dans les tests.");
}

domain::RoundaboutConfig scenarioConfig() {
    domain::RoundaboutConfig cfg;
    cfg.branchCount = domain::RoundaboutConfig::kNominalBranchCount;
    cfg.arcCapacity = domain::RoundaboutConfig::kSimulationCapacity;
    cfg.exitStorageCapacity = domain::RoundaboutConfig::kSimulationCapacity;
    cfg.reservedEmergencyCredits = 1;
    return cfg;
}

void testScenarioA() {
    domain::Simulation sim(scenarioConfig(), domain::AdmissionMode::NoRegulation);
    const int v1 = sim.addVehicle(0, 2);
    const int v2 = sim.addVehicle(1, 3);
    const int v3 = sim.addVehicle(2, 0);
    const int v4 = sim.addVehicle(3, 1);

    sim.advanceTo(2.0);
    for (bool cw : sim.crosswalkOccupied()) {
        require(!cw, "Scenario A t=2.0 : passages c0..c3 libres");
    }
    const auto occ2 = sim.arcOccupancies();
    require(occ2[0] == 1 && occ2[1] == 1 && occ2[2] == 1 && occ2[3] == 1,
            "Scenario A t=2.0 : somme |M(Ak)| = 4 = nK");

    sim.advanceTo(6.0);
    const auto& dl = sim.lastDeadlock();
    require(dl.detected, "Scenario A t=6.0 : interblocage doit etre detecte");
    require(dl.cycleVehicleIds.size() == 4, "Scenario A t=6.0 : circuit a 4 vehicules");
    (void)v1; (void)v2; (void)v3; (void)v4;
    std::cout << "[OK] Scenario A (§10) : interblocage detecte a t = 6.0 s.\n";
}

void setupScenarioBInitial(domain::Simulation& sim, int& v1, int& v2, int& v3, int& v4) {
    sim.addPedestrians(2, 3);
    sim.setBranchLightPhase(2, domain::LightPhase::PW, 0.0);

    v1 = sim.addVehicle(0, 2);
    sim.advanceTo(0.5);
    v4 = sim.addVehicle(3, 1);
    sim.advanceTo(1.0);
    v2 = sim.addVehicle(1, 3);
    sim.advanceTo(1.5);
    v3 = sim.addVehicle(2, 0);
}

void testScenarioB() {
    domain::Simulation sim(scenarioConfig(), domain::AdmissionMode::CreditRegulation);
    int v1 = 0, v2 = 0, v3 = 0, v4 = 0;
    setupScenarioBInitial(sim, v1, v2, v3, v4);

    require(sim.normalCreditsRemaining() == 0, "Scenario B t=1.5 : credits normaux epuises");
    require(findVehicle(sim, v2).phase == domain::VehiclePhase::Queued &&
            findVehicle(sim, v2).waitReason == domain::WaitReason::NoCredit,
            "Scenario B t=1.5 : V2 refoule en Q1 faute de credit");
    require(findVehicle(sim, v3).phase == domain::VehiclePhase::Queued,
            "Scenario B t=1.5 : V3 refoule en Q2");
    require(sim.lastInvariants().allOk(), "Scenario B t=1.5 : invariants OK");

    sim.advanceTo(10.0);
    require(findVehicle(sim, v1).phase == domain::VehiclePhase::ExitStorage,
            "Scenario B t=10.0 : V1 atteint S2");
    require(findVehicle(sim, v2).phase == domain::VehiclePhase::CrossingEntry,
            "Scenario B t=10.0 : V2 franchit t_eng_1 aussitot apres sortie de V1");

    sim.advanceTo(14.0);
    require(findVehicle(sim, v4).phase == domain::VehiclePhase::Exited,
            "Scenario B t=14.0 : V4 sorti par c1");

    sim.advanceTo(15.0);
    require(findVehicle(sim, v1).phase == domain::VehiclePhase::CrossingExit,
            "Scenario B t=15.0 : C2 libere, V1 entame c2");
    require(near(findVehicle(sim, v1).totalWaitTime, 5.0),
            "Scenario B : attente de V1 dans S2 = 5.0 s");

    sim.advanceTo(17.0);
    require(findVehicle(sim, v1).phase == domain::VehiclePhase::Exited,
            "Scenario B t=17.0 : V1 sorti");
    require(findVehicle(sim, v3).phase == domain::VehiclePhase::Queued &&
            findVehicle(sim, v3).waitReason == domain::WaitReason::ArcFull,
            "Scenario B t=17.0 : F2 vert mais A2 occupe par V2");

    sim.advanceTo(20.0);
    require(findVehicle(sim, v2).phase == domain::VehiclePhase::CrossingExit,
            "Scenario B t=20.0 : V2 sort en B3");
    require(findVehicle(sim, v3).phase == domain::VehiclePhase::CrossingEntry,
            "Scenario B t=20.0 : V3 franchit t_eng_2");

    sim.advanceTo(30.0);
    require(findVehicle(sim, v3).phase == domain::VehiclePhase::CrossingExit,
            "Scenario B t=30.0 : V3 quitte l'anneau (t_sor_0)");
    require(sim.normalCreditsRemaining() == 2 && sim.emergencyCreditsRemaining() == 1,
            "Scenario B t=30.0 : Cr = 2*nor + 1*urg");
    require(!sim.lastDeadlock().detected && sim.lastInvariants().allOk(),
            "Scenario B : aucun interblocage et invariants conserves");
    std::cout << "[OK] Scenario B (§10) : attente V1 = " << findVehicle(sim, v1).totalWaitTime
              << " s, sortie V3 de l'anneau a 30.0 s.\n";
}

void testScenarioC() {
    domain::Simulation sim(scenarioConfig(), domain::AdmissionMode::CreditRegulation);
    int v1 = 0, v2 = 0, v3 = 0, v4 = 0;
    setupScenarioBInitial(sim, v1, v2, v3, v4);

    sim.advanceTo(28.0);
    sim.addPedestrians(1, 2);
    sim.setBranchLightPhase(1, domain::LightPhase::PW, 0.0);

    sim.advanceTo(31.0);
    const int eId = sim.spawnEmergency(1, 3, domain::EmergencyKind::Ambulance);
    require(eId > 0, "Scenario C t=31.0 : ambulance detectee");
    const auto inhib = sim.inhibitedBranches();
    require(inhib[1] && inhib[2] && inhib[3] && !inhib[0],
            "Scenario C t=31.0 : U1, U2, U3 marques");
    require(sim.lightPhases()[1] == domain::LightPhase::PC,
            "Scenario C t=31.0 : B1 passe au degagement force PC");

    sim.advanceTo(33.0);
    const int v5 = sim.addVehicle(2, 0);
    sim.addPedestrians(3, 2);
    require(findVehicle(sim, v5).waitReason == domain::WaitReason::EmergencyInhibited,
            "Scenario C t=33.0 : V5 inhibe par U2");

    sim.advanceTo(37.0);
    require(!sim.crosswalkOccupied()[1], "Scenario C t=37.0 : C1 libere apres 6s de degagement");

    // Note : dd/vu = 100/14 = 7.142857 s -> entree a 38.142857 s (arrondi a 38,1 dans le PDF).
    const double tEnterExpected = 31.0 + 100.0 / 14.0;
    sim.advanceTo(tEnterExpected);
    require(findVehicle(sim, eId).phase == domain::VehiclePhase::CrossingEntry,
            "Scenario C t=38.14 : E franchit t_eng_urg_1");

    sim.advanceTo(tEnterExpected + 2.0);
    require(!sim.inhibitedBranches()[1], "Scenario C t=40.14 : U1 leve apres c1");

    sim.advanceTo(tEnterExpected + 6.0);
    require(!sim.inhibitedBranches()[2], "Scenario C t=44.14 : U2 leve au passage de B2");
    require(findVehicle(sim, v5).phase == domain::VehiclePhase::Queued,
            "Scenario C t=44.14 : V5 attend encore car a2 occupe par E");

    sim.advanceTo(tEnterExpected + 10.0);
    require(findVehicle(sim, v5).phase == domain::VehiclePhase::CrossingEntry,
            "Scenario C t=48.14 : V5 entre aussitot que E quitte a2");

    const double tExitExpected = tEnterExpected + 12.0;
    sim.advanceTo(tExitExpected);
    require(findVehicle(sim, eId).phase == domain::VehiclePhase::Exited,
            "Scenario C t=50.14 : E a quitte le systeme");
    require(!sim.inhibitedBranches()[3], "Scenario C t=50.14 : U3 leve");
    require(sim.pedestrians()[3].crossingActive,
            "Scenario C t=50.14 : la phase pietonne differee de B3 demarre");

    const double te = findVehicle(sim, eId).exitTime - findVehicle(sim, eId).entryTime;
    const double v5Wait = findVehicle(sim, v5).totalWaitTime;
    require(near(te, 12.0, 1e-4), "Scenario C : temps de traversee T_E = 12.0 s");
    require(near(v5Wait, tEnterExpected + 10.0 - 33.0, 1e-4),
            "Scenario C : attente de V5 = 15.14 s (15,1 s arrondi dans le PDF)");
    require(sim.lastInvariants().allOk() && !sim.lastDeadlock().detected,
            "Scenario C : invariants OK et aucun interblocage");

    std::cout << "[OK] Scenario C (§10) : entree E = " << findVehicle(sim, eId).entryTime
              << " s, sortie = " << findVehicle(sim, eId).exitTime
              << " s, T_E = " << te << " s, attente V5 = " << v5Wait << " s.\n";
}

void testAppControllerScenarios() {
    domain::Simulation sim;
    app::SimulationRepository repo;
    app::SimulationController ctrl(sim, repo);

    // Test changement de n de 3 a 12 via commandes app/.
    for (const int n : {3, 6, 12}) {
        ctrl.handle(app::SetBranchCount{n});
        ctrl.handle(app::AddRandomVehicles{4});
        ctrl.update(0.1);
        const auto& snap = repo.latest();
        require(snap.branchCount == n, "Snapshot reflete le nouveau nombre de branches n");
        require(snap.invariants.allOk(), "Invariants OK apres changement dynamique de n");
    }

    // Rejoue Scenario A via SimulationController.
    ctrl.handle(app::LoadScenario{app::ScenarioId::A});
    for (int i = 0; i < 65; ++i) {
        ctrl.update(0.1);
    }
    require(repo.latest().deadlockDetected, "Controller : Scenario A detecte l'interblocage");

    // Rejoue Scenario C via SimulationController (demarre a t=28.0).
    ctrl.handle(app::LoadScenario{app::ScenarioId::C});
    require(near(repo.latest().timeSeconds, 28.0, 1e-4), "Controller : Scenario C demarre a t=28s");
    for (int i = 0; i < 230; ++i) {
        ctrl.update(0.1);
    }
    require(!repo.latest().deadlockDetected && repo.latest().invariants.allOk(),
            "Controller : Scenario C sans interblocage");
    std::cout << "[OK] Tests app/ (Controller, Repository, ScenarioCatalog) reussis.\n";
}

} // namespace

void runScenarioTests() {
    testScenarioA();
    testScenarioB();
    testScenarioC();
    testAppControllerScenarios();
}
