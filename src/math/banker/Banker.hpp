#pragma once

#include <cstddef>
#include <vector>

namespace math {

struct BankerState {
    std::vector<int> available;
    std::vector<std::vector<int>> max;
    std::vector<std::vector<int>> alloc;
};

struct BankerResult {
    bool safe = false;
    std::vector<std::size_t> safeSequence;
};

// Algorithme du banquier de Dijkstra [6] (§7).
class Banker {
public:
    // Need = Max - Alloc.
    static std::vector<std::vector<int>> computeNeed(const BankerState& state);

    // Teste l'existence d'une séquence sûre en O(m^2 * r).
    static BankerResult checkSafeState(const BankerState& state);

    // Simule l'allocation de request à processIndex et vérifie la sûreté.
    static BankerResult testRequest(const BankerState& state,
                                    std::size_t processIndex,
                                    const std::vector<int>& request);

    // Teste l'ajout d'un nouveau processus avec allocation initiale request.
    static BankerResult testNewProcessRequest(const BankerState& state,
                                              const std::vector<int>& maxNeed,
                                              const std::vector<int>& request);
};

} // namespace math
