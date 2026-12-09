#include "InvariantChecker.hpp"

namespace domain {

InvariantReport InvariantChecker::check(const RoundaboutConfig& config,
                                        const RoundaboutNet& net,
                                        const std::vector<TrafficLightCycle>& lights,
                                        AdmissionMode mode) {
    InvariantReport r;
    const int n = config.branchCount;
    const auto& m = net.petri.marking();

    int totalRingTokens = 0;
    for (int j = 0; j < n; ++j) {
        const auto sj = static_cast<std::size_t>(j);
        const int aCount = static_cast<int>(m[net.aPlaces[sj]].size());
        const int aLibCount = static_cast<int>(m[net.aLibPlaces[sj]].size());
        const int sCount = static_cast<int>(m[net.sPlaces[sj]].size());
        const int sLibCount = static_cast<int>(m[net.sLibPlaces[sj]].size());

        // (I1) |M(A_k)| + |M(Alib_k)| = K et |M(S_j)| + |M(Slib_j)| = kappa
        if (aCount + aLibCount != config.arcCapacity ||
            sCount + sLibCount != config.exitStorageCapacity) {
            r.i1Ok = false;
        }
        totalRingTokens += aCount;

        // (I3) |M(C_j)| + |M(X_j)| + |M(Y_j)| + |M(P_j)| = 1
        const int cSum = static_cast<int>(
            m[net.cPlaces[sj]].size() + m[net.xPlaces[sj]].size() +
            m[net.yPlaces[sj]].size() + m[net.pPlaces[sj]].size());
        if (cSum != 1) {
            r.i3Ok = false;
        }

        // (S3) jamais deux feux conflictuels au vert
        if (lights[sj].isVehicleGreen() && lights[sj].isPedestrianPhaseActive()) {
            r.s3Ok = false;
        }
    }

    r.i2Applicable = (mode == AdmissionMode::CreditRegulation);
    if (r.i2Applicable) {
        const int crCount = static_cast<int>(m[net.crPlace].size());
        const int expected = n * config.arcCapacity - 1;
        // (I2) |M(Cr)| + sum |M(A_k)| = nK - 1
        r.i2Ok = (crCount + totalRingTokens == expected);
        // (Th. 1) sum |M(A_k)| <= nK - 1
        r.th1Ok = (totalRingTokens <= expected);
    }

    return r;
}

} // namespace domain
