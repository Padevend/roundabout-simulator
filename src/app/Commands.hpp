#pragma once

#include <variant>

namespace app {

enum class PolicyType { NoRegulation, CreditRegulation, BankerRegulation };
enum class ScenarioId { A, B, C };
enum class EmergencyType { Police, Fire, Ambulance };

struct AddVehicle { int origin = 0; int destination = 1; };
struct AddRandomVehicles { int count = 1; };
struct AddPedestrians { int branch = 0; int count = 1; };
struct SpawnEmergency { int origin = 0; int destination = 2; EmergencyType kind = EmergencyType::Ambulance; };
struct SetBranchCount { int branchCount = 3; };
struct SetCapacity { int arcCapacity = 1; };
struct SetPolicy { PolicyType policy = PolicyType::CreditRegulation; };
struct SetSpeed { double factor = 1.0; };
struct Pause {};
struct Resume {};
struct Step {};
struct Reset {};
struct LoadScenario { ScenarioId scenario = ScenarioId::A; };

using Command = std::variant<
    AddVehicle, AddRandomVehicles, AddPedestrians, SpawnEmergency,
    SetBranchCount, SetCapacity, SetPolicy, SetSpeed,
    Pause, Resume, Step, Reset, LoadScenario
>;

} // namespace app
