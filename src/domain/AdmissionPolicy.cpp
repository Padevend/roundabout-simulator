#include "AdmissionPolicy.hpp"
#include "RingIndex.hpp"
#include "banker/Banker.hpp"

namespace domain {

AdmissionDecision NoRegulation::evaluate(const AdmissionContext& /*ctx*/) const {
    return AdmissionDecision{true, WaitReason::None, true};
}

AdmissionDecision CreditRegulation::evaluate(const AdmissionContext& ctx) const {
    if (ctx.candidate.category == VehicleCategory::Emergency) {
        if (ctx.emergencyCreditsRemaining > 0) {
            return AdmissionDecision{true, WaitReason::None, true};
        }
        return AdmissionDecision{false, WaitReason::NoCredit, false};
    }
    if (ctx.normalCreditsRemaining > 0) {
        return AdmissionDecision{true, WaitReason::None, true};
    }
    return AdmissionDecision{false, WaitReason::NoCredit, false};
}

AdmissionDecision BankerRegulation::evaluate(const AdmissionContext& ctx) const {
    const int n = ctx.config.branchCount;
    const RingIndex ring(n);

    math::BankerState state;
    state.available = ctx.arcFreeSlots;

    const auto buildPathVector = [&](int startArc, int dest) {
        std::vector<int> vec(static_cast<std::size_t>(n), 0);
        int cur = startArc;
        while (cur != dest) {
            vec[static_cast<std::size_t>(cur)] = 1;
            cur = ring.next(cur);
        }
        return vec;
    };

    for (const auto& rv : ctx.ringVehicles) {
        std::vector<int> alloc(static_cast<std::size_t>(n), 0);
        alloc[static_cast<std::size_t>(rv.currentArc)] = 1;
        state.alloc.push_back(std::move(alloc));
        state.max.push_back(buildPathVector(rv.currentArc, rv.destination));
    }

    std::vector<int> maxNeed = buildPathVector(ctx.candidate.origin, ctx.candidate.destination);
    std::vector<int> request(static_cast<std::size_t>(n), 0);
    request[static_cast<std::size_t>(ctx.candidate.origin)] = 1;

    const auto res = math::Banker::testNewProcessRequest(state, maxNeed, request);
    if (!res.safe) {
        return AdmissionDecision{false, WaitReason::BankerUnsafe, false};
    }
    return AdmissionDecision{true, WaitReason::None, true};
}

std::unique_ptr<AdmissionPolicy> makeAdmissionPolicy(AdmissionMode mode) {
    switch (mode) {
        case AdmissionMode::NoRegulation: return std::make_unique<NoRegulation>();
        case AdmissionMode::CreditRegulation: return std::make_unique<CreditRegulation>();
        case AdmissionMode::BankerRegulation: return std::make_unique<BankerRegulation>();
    }
    return std::make_unique<CreditRegulation>();
}

} // namespace domain
