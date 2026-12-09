#pragma once

#include "Commands.hpp"

#include <optional>
#include <string>
#include <vector>

namespace app {

enum class VehicleKindView { Normal, Emergency };
enum class EmergencyKindView { None, Police, Fire, Ambulance };

enum class VehiclePhaseView {
    Approaching,
    Queued,
    CrossingEntry,
    OnRing,
    ExitStorage,
    CrossingExit,
    Exited
};

enum class WaitStateView {
    None,
    RedLight,
    NoCredit,
    RingPriority,
    ArcFull,
    BankerUnsafe,
    EmergencyInhibited,
    CrosswalkBusy
};

enum class VehicleLightColor { Green, Orange, Red };
enum class PedLightColor { Walk, Flashing, Red };

struct VehicleView {
    int id = 0;
    int origin = 0;
    int destination = 0;
    VehicleKindView category = VehicleKindView::Normal;
    EmergencyKindView emergencyKind = EmergencyKindView::None;
    VehiclePhaseView phase = VehiclePhaseView::Queued;
    int locationIndex = 0;
    double progress = 0.0;
    int queueRank = 0;
    WaitStateView waitState = WaitStateView::None;
    bool inDeadlockCycle = false;
};

struct BranchLightView {
    VehicleLightColor vehicleLight = VehicleLightColor::Green;
    PedLightColor pedLight = PedLightColor::Red;
    std::string phaseLabel = "VV";
    double phaseClock = 0.0;
};

struct InvariantStatusView {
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

// Instantané immuable fourni à l'UI sans exposer le domaine.
struct Snapshot {
    int branchCount = 3;
    int arcCapacity = 1;
    int exitStorageCapacity = 1;
    int reservedEmergencyCredits = 1;

    double timeSeconds = 0.0;
    double speedFactor = 1.0;
    bool paused = false;
    PolicyType policy = PolicyType::CreditRegulation;
    std::optional<ScenarioId> activeScenario;

    std::vector<VehicleView> vehicles;
    std::vector<int> queuesPerBranch;
    std::vector<int> exitStoragesPerBranch;
    std::vector<int> pedestriansWaitingPerBranch;
    std::vector<int> pedestriansCrossingPerBranch;
    std::vector<bool> crosswalkOccupiedPerBranch;
    std::vector<BranchLightView> lights;
    std::vector<bool> inhibitedBranches;

    int normalCreditsRemaining = 0;
    int emergencyCreditsRemaining = 0;
    int maxNormalCredits = 0;
    int maxEmergencyCredits = 0;

    std::vector<int> arcOccupancies;
    int totalRingOccupancy = 0;
    int ringLimit = 0;

    InvariantStatusView invariants;
    bool deadlockDetected = false;
    std::string deadlockReason;
    std::vector<int> deadlockCycleVehicleIds;
    std::vector<int> deadlockCycleArcs;
    bool bankerSafe = true;

    double averageWaitSeconds = 0.0;
    double maxWaitSeconds = 0.0;
    double maxPedWaitSeconds = 0.0;
    int exitedCount = 0;
    double throughputPerHour = 0.0;
    std::vector<std::string> eventLog;
};

} // namespace app
