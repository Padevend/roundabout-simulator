#pragma once

namespace domain {

// Paramètres du modèle issus du tableau 5 du document de référence.
struct RoundaboutConfig {
    static constexpr int kNominalBranchCount = 4;
    static constexpr int kNominalCapacity = 2;
    static constexpr int kSimulationCapacity = 1;

    int branchCount = kNominalBranchCount;
    int arcCapacity = kSimulationCapacity;
    int exitStorageCapacity = kSimulationCapacity;
    int reservedEmergencyCredits = 1;

    double arcTravelDuration = 4.0;      // tau_a (s)
    double crosswalkDuration = 2.0;      // tau_c (s)
    double greenVehicleDuration = 38.0;  // g_v (s)
    double orangeDuration = 3.0;         // tau_o (s)
    double allRedDuration = 2.0;         // tau_r (s)
    double pedWalkDuration = 9.0;        // g_w (s)
    double pedClearanceDuration = 6.0;   // g_c (s)

    double emergencySpeed = 14.0;        // v_u (m/s)
    double detectionDistance = 100.0;    // d_d (m)
    unsigned int rngSeed = 42u;
};

} // namespace domain
