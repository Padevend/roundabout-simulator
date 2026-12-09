#pragma once

namespace domain {

// Arithmétique modulaire isolée pour les n branches du rond-point (H1).
class RingIndex {
public:
    explicit RingIndex(int branchCount) noexcept : branchCount_(branchCount) {}

    int count() const noexcept { return branchCount_; }

    int wrap(int index) const noexcept {
        const int r = index % branchCount_;
        return (r < 0) ? (r + branchCount_) : r;
    }

    int next(int index, int step = 1) const noexcept { return wrap(index + step); }
    int prev(int index, int step = 1) const noexcept { return wrap(index - step); }

    // Longueur du trajet l(v) = (d - o) mod n (H3).
    int distance(int origin, int destination) const noexcept {
        return wrap(destination - origin);
    }

private:
    int branchCount_;
};

} // namespace domain
