#include "Banker.hpp"

#include <stdexcept>

namespace math {

namespace {

bool vectorLessOrEqual(const std::vector<int>& a, const std::vector<int>& b) {
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i] > b[i]) {
            return false;
        }
    }
    return true;
}

void validateDimensions(const BankerState& state) {
    const std::size_t resources = state.available.size();
    const std::size_t processes = state.max.size();
    if (state.alloc.size() != processes) {
        throw std::invalid_argument("Max et Alloc doivent avoir le même nombre de processus.");
    }
    for (std::size_t i = 0; i < processes; ++i) {
        if (state.max[i].size() != resources || state.alloc[i].size() != resources) {
            throw std::invalid_argument("Dimension de ressources incohérente dans BankerState.");
        }
        for (std::size_t j = 0; j < resources; ++j) {
            if (state.alloc[i][j] < 0 || state.max[i][j] < state.alloc[i][j]) {
                throw std::invalid_argument("Allocation invalide (Alloc > Max ou négative).");
            }
        }
    }
}

} // namespace

std::vector<std::vector<int>> Banker::computeNeed(const BankerState& state) {
    validateDimensions(state);
    const std::size_t processes = state.max.size();
    const std::size_t resources = state.available.size();
    std::vector<std::vector<int>> need(processes, std::vector<int>(resources, 0));
    for (std::size_t i = 0; i < processes; ++i) {
        for (std::size_t j = 0; j < resources; ++j) {
            need[i][j] = state.max[i][j] - state.alloc[i][j];
        }
    }
    return need;
}

BankerResult Banker::checkSafeState(const BankerState& state) {
    const auto need = computeNeed(state);
    const std::size_t processes = state.max.size();
    const std::size_t resources = state.available.size();

    std::vector<int> work = state.available;
    std::vector<bool> finished(processes, false);
    BankerResult result;
    result.safeSequence.reserve(processes);

    // Recherche itérative d'un processus dont Need(v) <= Work (§7).
    bool progressed = true;
    while (progressed) {
        progressed = false;
        for (std::size_t p = 0; p < processes; ++p) {
            if (finished[p] || !vectorLessOrEqual(need[p], work)) {
                continue;
            }
            for (std::size_t r = 0; r < resources; ++r) {
                work[r] += state.alloc[p][r];
            }
            finished[p] = true;
            result.safeSequence.push_back(p);
            progressed = true;
        }
    }

    result.safe = (result.safeSequence.size() == processes);
    if (!result.safe) {
        result.safeSequence.clear();
    }
    return result;
}

BankerResult Banker::testRequest(const BankerState& state,
                                 std::size_t processIndex,
                                 const std::vector<int>& request) {
    validateDimensions(state);
    const std::size_t resources = state.available.size();
    if (processIndex >= state.max.size() || request.size() != resources) {
        throw std::invalid_argument("Requête invalide pour le banquier.");
    }

    BankerState candidate = state;
    for (std::size_t r = 0; r < resources; ++r) {
        const int need = candidate.max[processIndex][r] - candidate.alloc[processIndex][r];
        if (request[r] < 0 || request[r] > need || request[r] > candidate.available[r]) {
            return BankerResult{false, {}};
        }
        candidate.available[r] -= request[r];
        candidate.alloc[processIndex][r] += request[r];
    }
    return checkSafeState(candidate);
}

BankerResult Banker::testNewProcessRequest(const BankerState& state,
                                           const std::vector<int>& maxNeed,
                                           const std::vector<int>& request) {
    validateDimensions(state);
    const std::size_t resources = state.available.size();
    if (maxNeed.size() != resources || request.size() != resources) {
        throw std::invalid_argument("Dimension invalide pour un nouveau processus.");
    }
    BankerState candidate = state;
    candidate.max.push_back(maxNeed);
    candidate.alloc.emplace_back(resources, 0);
    return testRequest(candidate, candidate.max.size() - 1, request);
}

} // namespace math
