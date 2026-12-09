#include "automata/TimedAutomaton.hpp"
#include "banker/Banker.hpp"
#include "graph/DirectedGraph.hpp"
#include "petri/PetriNet.hpp"
#include "petri/TimedColoredPetriNet.hpp"
#include "scheduling/PriorityScheduler.hpp"
#include "verification/StateSpaceExplorer.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(std::string("Echec assertion math : ") + message);
    }
}

void testPetriNetAndPInvariants() {
    // Petit réseau P/T modélisant un verrou C partagé entre deux usages X et Y (Fig. 2).
    math::PetriNet net;
    const auto pC = net.addPlace("C", 1);
    const auto pX = net.addPlace("X", 0);
    const auto pY = net.addPlace("Y", 0);

    const auto tEnterX = net.addTransition("enter_X");
    const auto tExitX = net.addTransition("exit_X");
    const auto tEnterY = net.addTransition("enter_Y");
    const auto tExitY = net.addTransition("exit_Y");

    net.setPre(pC, tEnterX, 1);
    net.setPost(pX, tEnterX, 1);
    net.setPre(pX, tExitX, 1);
    net.setPost(pC, tExitX, 1);

    net.setPre(pC, tEnterY, 1);
    net.setPost(pY, tEnterY, 1);
    net.setPre(pY, tExitY, 1);
    net.setPost(pC, tExitY, 1);

    // P-invariant : C + X + Y = 1 (y^T * C = 0).
    require(net.isPInvariant({1, 1, 1}), "y=(1,1,1) doit etre un P-invariant");
    require(!net.isPInvariant({1, 2, 1}), "y=(1,2,1) ne doit pas etre un P-invariant");

    auto m = net.initialMarking();
    require(net.isEnabled(tEnterX, m), "enter_X doit etre franchissable");
    m = net.fire(tEnterX, m);
    require(!net.isEnabled(tEnterY, m), "enter_Y interdit quand X occupe C");
    require(net.evaluateLinearForm({1, 1, 1}, m) == 1, "P-invariant conserve apres franchissement");
    require(net.verifyStateEquation(m, {1, 0, 0, 0}), "Equation d'etat M = M0 + C*sigma");

    m = net.fire(tExitX, m);
    m = net.fire(tEnterY, m);
    require(net.verifyStateEquation(m, {1, 1, 1, 0}), "Equation d'etat apres sequence");
    require(net.evaluateLinearForm({1, 1, 1}, m) == 1, "P-invariant toujours egal a 1");
}

struct TestToken {
    int id = 0;
    int tag = 0; // 0 = normal, 1 = prioritaire
};

void testTimedColoredPetriNet() {
    math::TimedColoredPetriNet<TestToken> cpn;
    const auto pIn = cpn.addPlace("In");
    const auto pHold = cpn.addPlace("Hold");
    const auto pOut = cpn.addPlace("Out");
    const auto pInhib = cpn.addPlace("Inhib");

    // Transition prioritaire (tag == 1) qui ignore l'inhibiteur.
    cpn.addTransition({
        "t_prio",
        10,
        0.0,
        {{pIn, math::ArcKind::Normal, [](const TestToken& t) { return t.tag == 1; }, {}}},
        {{pHold, [](const std::vector<TestToken>& b, double now) {
            return std::vector<math::TimedToken<TestToken>>{{b[0], now, 0}};
        }}},
        {}
    });

    // Transition normale bloquée si pInhib non vide.
    cpn.addTransition({
        "t_norm",
        1,
        0.0,
        {
            {pIn, math::ArcKind::Normal, [](const TestToken& t) { return t.tag == 0; }, {}},
            {pInhib, math::ArcKind::Inhibitor, {}, {}}
        },
        {{pHold, [](const std::vector<TestToken>& b, double now) {
            return std::vector<math::TimedToken<TestToken>>{{b[0], now, 0}};
        }}},
        {}
    });

    // Transition temporisée avec délai 2.0 s.
    cpn.addTransition({
        "t_done",
        5,
        2.0,
        {{pHold, math::ArcKind::Normal, {}, {}}},
        {{pOut, [](const std::vector<TestToken>& b, double now) {
            return std::vector<math::TimedToken<TestToken>>{{b[0], now, 0}};
        }}},
        {}
    });

    cpn.addToken(pInhib, TestToken{99, 0});
    cpn.addToken(pIn, TestToken{1, 0});
    cpn.addToken(pIn, TestToken{2, 1});

    const auto r1 = cpn.fireAllReady();
    require(r1.size() == 1 && r1[0].name == "t_prio" && r1[0].boundColors[0].id == 2,
            "Seul le jeton prioritaire franchit quand inhibiteur actif");
    require(cpn.tokens(pIn).size() == 1 && cpn.tokens(pHold).size() == 1, "Marquage intermediaire");

    const auto nextT = cpn.nextEventTime();
    require(nextT.has_value() && std::abs(*nextT - 2.0) < 1e-9, "Prochain evenement a t=2.0");

    const auto r2 = cpn.advanceTo(2.0);
    require(r2.size() == 1 && r2[0].name == "t_done", "t_done franchie a t=2.0");
    require(cpn.tokens(pOut).size() == 1 && cpn.tokens(pOut)[0].color.id == 2, "Jeton sorti a t=2.0");

    cpn.clearPlace(pInhib);
    const auto r3 = cpn.fireAllReady();
    require(r3.size() == 1 && r3[0].name == "t_norm" && r3[0].boundColors[0].id == 1,
            "t_norm franchie une fois l'inhibiteur leve");
}

void testTimedAutomaton() {
    math::TimedAutomaton aut;
    const auto sGreen = aut.addState("VV", 38.0);
    const auto sOrange = aut.addState("VO", 3.0);
    const auto sRed = aut.addState("TR1", 2.0);
    const auto sUrg = aut.addState("UR", std::nullopt);

    aut.addTransition({sGreen, sOrange, [](double x) { return x >= 38.0; }, true, "to_orange"});
    aut.addTransition({sOrange, sRed, [](double x) { return x >= 3.0; }, true, "to_red"});
    aut.addTransition({sRed, sGreen, [](double x) { return x >= 2.0; }, true, "to_green"});
    aut.setInitialState(sGreen, 0.0);

    aut.advance(38.0);
    require(aut.currentState() == sOrange && std::abs(aut.clock()) < 1e-9,
            "Passage en orange avec remise a zero a 38s");
    aut.advance(4.0);
    require(aut.currentState() == sRed && std::abs(aut.clock() - 1.0) < 1e-9,
            "Passage en tout-rouge a 41s avec horloge a 1s");
    aut.forceState(sUrg, true);
    require(aut.currentState() == sUrg && std::abs(aut.clock()) < 1e-9,
            "Preemption vers UR");
}

void testDirectedGraphCycle() {
    // Graphe sans circuit.
    math::DirectedGraph chain(4);
    chain.addEdge(0, 1);
    chain.addEdge(1, 2);
    chain.addEdge(2, 3);
    require(!chain.findCycle().has_value(), "Une chaine est acyclique");

    // Circuit d'allocation a 4 vehicules (Fig. 4a : 8 sommets a0..a3, V0..V3).
    math::DirectedGraph alloc(8);
    // Ressources 0..3 (a0..a3), processus 4..7 (V0..V3).
    for (std::size_t k = 0; k < 4; ++k) {
        const std::size_t arc = k;
        const std::size_t veh = 4 + k;
        const std::size_t nextArc = (k + 1) % 4;
        alloc.addEdge(arc, veh);     // arc alloue au vehicule
        alloc.addEdge(veh, nextArc); // vehicule attend l'arc suivant
    }
    const auto cycle = alloc.findCycle();
    require(cycle.has_value() && cycle->size() == 8,
            "Circuit complet a 4 vehicules et 4 arcs detecte");
}

void testBankerSection7() {
    // Exemple exact du §7 (p. 8) : n=4, K=1, V1(0->2), V2(1->3), V3(2->0), Available=0001.
    const math::BankerState state{
        {0, 0, 0, 1},
        {
            {1, 1, 0, 0}, // V1 (0 -> 2)
            {0, 1, 1, 0}, // V2 (1 -> 3)
            {0, 0, 1, 1}  // V3 (2 -> 0)
        },
        {
            {1, 0, 0, 0},
            {0, 1, 0, 0},
            {0, 0, 1, 0}
        }
    };

    const auto need = math::Banker::computeNeed(state);
    require(need[0] == std::vector<int>({0, 1, 0, 0}), "Need(V1) = 0100");
    require(need[1] == std::vector<int>({0, 0, 1, 0}), "Need(V2) = 0010");
    require(need[2] == std::vector<int>({0, 0, 0, 1}), "Need(V3) = 0001");

    const auto res = math::Banker::checkSafeState(state);
    require(res.safe, "Etat initial du §7 doit etre sur");
    require(res.safeSequence == std::vector<std::size_t>({2, 1, 0}),
            "Sequence sure attendue : <V3, V2, V1>");

    // Demande de V4 (trajet a3, a0 : Max = 1001) pour a3 (request = 0001) -> refusee.
    const auto reqV4 = math::Banker::testNewProcessRequest(state, {1, 0, 0, 1}, {0, 0, 0, 1});
    require(!reqV4.safe && reqV4.safeSequence.empty(),
            "La demande de V4 doit etre refusee (etat non sur)");
}

void testPriorityScheduler() {
    math::PriorityScheduler<std::string> sched;
    require(!sched.enqueue("normal_1", 1), "Premiere tache sans preemption");
    require(!sched.enqueue("normal_2", 1), "Meme priorite ne preempte pas");
    require(sched.enqueue("urgence", 10), "Priorite superieure doit preempter");
    require(*sched.activeTask() == "urgence", "Urgence active en priorite");

    require(*sched.completeActive() == "urgence", "Fin urgence");
    require(*sched.activeTask() == "normal_1", "Reprise FIFO de normal_1");
    require(*sched.completeActive() == "normal_1", "Fin normal_1");
    require(*sched.activeTask() == "normal_2", "Execution normal_2");
}

void testStateSpaceExplorer() {
    // Anneau P/T a 3 arcs (K=1) ou chaque vehicule doit parcourir deux arcs avant de sortir.
    auto buildRing = [](int credits) {
        math::PetriNet net;
        const auto pCr = net.addPlace("Cr", credits);
        std::vector<math::PetriNet::PlaceId> inArc;
        std::vector<math::PetriNet::PlaceId> outArc;
        std::vector<math::PetriNet::PlaceId> freeArc;
        for (std::size_t k = 0; k < 3; ++k) {
            inArc.push_back(net.addPlace("A_in_" + std::to_string(k), 0));
            outArc.push_back(net.addPlace("A_out_" + std::to_string(k), 0));
            freeArc.push_back(net.addPlace("Alib_" + std::to_string(k), 1));
        }
        for (std::size_t k = 0; k < 3; ++k) {
            const std::size_t next = (k + 1) % 3;
            const auto tEnter = net.addTransition("enter_" + std::to_string(k));
            net.setPre(freeArc[k], tEnter, 1);
            net.setPre(pCr, tEnter, 1);
            net.setPost(inArc[k], tEnter, 1);

            const auto tAdv = net.addTransition("adv_" + std::to_string(k));
            net.setPre(inArc[k], tAdv, 1);
            net.setPre(freeArc[next], tAdv, 1);
            net.setPost(outArc[next], tAdv, 1);
            net.setPost(freeArc[k], tAdv, 1);

            const auto tExit = net.addTransition("exit_" + std::to_string(k));
            net.setPre(outArc[k], tExit, 1);
            net.setPost(freeArc[k], tExit, 1);
            net.setPost(pCr, tExit, 1);
        }
        return net;
    };

    const auto safeNet = buildRing(2);
    const auto safeReport = math::StateSpaceExplorer::explore(safeNet);
    require(!safeReport.limitReached && safeReport.deadlockMarkings.empty(),
            "Anneau a 3 arcs et 2 credits sans interblocage");

    const auto unsafeNet = buildRing(3);
    const auto unsafeReport = math::StateSpaceExplorer::explore(unsafeNet);
    require(unsafeReport.deadlockMarkings.size() == 1,
            "Anneau sans restriction a exactement 1 marquage d'interblocage");
}

} // namespace

void runMathTests() {
    testPetriNetAndPInvariants();
    testTimedColoredPetriNet();
    testTimedAutomaton();
    testDirectedGraphCycle();
    testBankerSection7();
    testPriorityScheduler();
    testStateSpaceExplorer();
    std::cout << "[OK] Tests math/ reussis.\n";
}
