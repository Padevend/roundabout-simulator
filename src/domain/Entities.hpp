#pragma once

#include <string>
#include <vector>

namespace domain {

enum class VehicleCategory { Normal, Emergency };
enum class EmergencyKind { None, Police, Fire, Ambulance };
enum class AdmissionMode { NoRegulation, CreditRegulation, BankerRegulation };

enum class VehiclePhase {
    Approaching,   // Véhicule prioritaire détecté à distance d_d en amont de c_j
    Queued,        // En file d'entrée Q_j
    CrossingEntry, // Traversée du passage piéton d'entrée X_j
    OnRing,        // En circulation sur l'arc A_k
    ExitStorage,   // En stockage de sortie S_j
    CrossingExit,  // Traversée du passage piéton de sortie Y_j
    Exited         // Sorti du système
};

enum class WaitReason {
    None,
    RedLight,
    NoCredit,
    RingPriority,
    ArcFull,
    BankerUnsafe,
    EmergencyInhibited,
    CrosswalkBusy
};

// États de l'automate des feux d'une branche (Fig. 3).
enum class LightPhase {
    VV,  // F_j = vert, G_j = rouge
    VO,  // F_j = orange, G_j = rouge
    TR1, // Tout rouge avant piétons / retour vert
    PW,  // G_j = vert (marche piétonne)
    PC,  // G_j = clignotant (dégagement piéton)
    TR2, // Tout rouge après dégagement
    UR   // Préemption urgence : tout rouge sauf itinéraire
};

// Jeton coloré porté par le réseau de Petri (Éq. 2, §4).
struct VehicleToken {
    int vehicleId = 0;
    int origin = 0;
    int destination = 0;
    VehicleCategory category = VehicleCategory::Normal;
    int location = 0; // Indice de branche ou d'arc courant
};

// État complet d'un véhicule suivi par la simulation.
struct Vehicle {
    int id = 0;
    int origin = 0;
    int destination = 0;
    VehicleCategory category = VehicleCategory::Normal;
    EmergencyKind emergencyKind = EmergencyKind::None;

    VehiclePhase phase = VehiclePhase::Queued;
    int locationIndex = 0; // Branche j ou arc k
    double arrivalTime = 0.0;
    double entryTime = -1.0;
    double exitTime = -1.0;
    double phaseStartTime = 0.0;
    double phaseEndTime = 0.0;
    double totalWaitTime = 0.0;
    WaitReason waitReason = WaitReason::None;
};

struct PedestrianBranchState {
    int waitingCount = 0;
    bool crossingActive = false;
    int crossingCount = 0;
    double oldestWaitStart = -1.0;
};

struct InvariantReport {
    bool i1Ok = true;
    bool i2Applicable = true;
    bool i2Ok = true;
    bool th1Ok = true;
    bool i3Ok = true;
    bool s3Ok = true;
    bool allOk() const noexcept {
        return i1Ok && (!i2Applicable || (i2Ok && th1Ok)) && i3Ok && s3Ok;
    }
};

struct DeadlockReport {
    bool detected = false;
    std::string reason;
    std::vector<int> cycleVehicleIds;
    std::vector<int> cycleArcIndices;
};

} // namespace domain
