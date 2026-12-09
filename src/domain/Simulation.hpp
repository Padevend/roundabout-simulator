#pragma once

#include "Entities.hpp"
#include "RoundaboutConfig.hpp"

#include <memory>
#include <string>
#include <vector>

namespace domain {

// Façade déterministe et mono-thread du domaine métier.
class Simulation {
public:
    explicit Simulation(const RoundaboutConfig& config = RoundaboutConfig{},
                        AdmissionMode mode = AdmissionMode::CreditRegulation);
    ~Simulation();

    Simulation(const Simulation&) = delete;
    Simulation& operator=(const Simulation&) = delete;

    void advance(double dt);
    void advanceTo(double targetTime);
    void stepToNextEvent();
    void reset(const RoundaboutConfig& config,
               AdmissionMode mode = AdmissionMode::CreditRegulation);

    void setAdmissionMode(AdmissionMode mode);
    AdmissionMode admissionMode() const noexcept;

    int addVehicle(int origin,
                   int destination,
                   VehicleCategory category = VehicleCategory::Normal,
                   EmergencyKind kind = EmergencyKind::None);
    void addRandomVehicles(int count);
    void addPedestrians(int branch, int count);
    int spawnEmergency(int origin,
                       int destination,
                       EmergencyKind kind = EmergencyKind::Ambulance);
    void setBranchLightPhase(int branch, LightPhase phase, double phaseClock = 0.0);

    double currentTime() const noexcept;
    const RoundaboutConfig& config() const noexcept;
    const std::vector<Vehicle>& vehicles() const noexcept;
    const std::vector<PedestrianBranchState>& pedestrians() const noexcept;
    std::vector<LightPhase> lightPhases() const;
    std::vector<double> lightClocks() const;
    const std::vector<bool>& inhibitedBranches() const noexcept;
    std::vector<int> arcOccupancies() const;
    std::vector<int> queueLengths() const;
    std::vector<int> exitStorageOccupancies() const;
    std::vector<bool> crosswalkOccupied() const;

    int normalCreditsRemaining() const noexcept;
    int emergencyCreditsRemaining() const noexcept;
    const InvariantReport& lastInvariants() const noexcept;
    const DeadlockReport& lastDeadlock() const noexcept;
    bool bankerSafeAdvice() const;

    double averageWaitTime() const noexcept;
    double maxWaitTime() const noexcept;
    double maxPedestrianWaitTime() const noexcept;
    int exitedVehicleCount() const noexcept;
    double throughputPerHour() const noexcept;
    const std::vector<std::string>& eventLog() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace domain
