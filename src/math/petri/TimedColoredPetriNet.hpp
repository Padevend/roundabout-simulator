#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace math {

enum class ArcKind { Normal, Test, Inhibitor };

template <typename Color>
struct TimedToken {
    Color color{};
    double readyTime = 0.0;
    std::uint64_t sequence = 0;
};

// Moteur générique de réseau de Petri coloré temporisé (Définition 2, §4).
template <typename Color>
class TimedColoredPetriNet {
public:
    using PlaceId = std::size_t;
    using TransitionId = std::size_t;
    using TokenList = std::vector<TimedToken<Color>>;
    using Marking = std::vector<TokenList>;

    using TokenFilter = std::function<bool(const Color&)>;
    using PlacePredicate = std::function<bool(const std::vector<Color>&, const Marking&)>;
    using GuardFn = std::function<bool(const std::vector<Color>&, const Marking&)>;
    using OutputExpr = std::function<std::vector<TimedToken<Color>>(const std::vector<Color>&, double)>;

    struct InputArc {
        PlaceId place = 0;
        ArcKind kind = ArcKind::Normal;
        TokenFilter tokenFilter;
        PlacePredicate placePredicate;
    };

    struct OutputArc {
        PlaceId place = 0;
        OutputExpr produce;
    };

    struct TransitionDef {
        std::string name;
        int priority = 0;
        double delay = 0.0;
        std::vector<InputArc> inputs;
        std::vector<OutputArc> outputs;
        GuardFn guard;
    };

    struct FiringRecord {
        TransitionId transition = 0;
        std::string name;
        double time = 0.0;
        std::vector<Color> boundColors;
    };

    PlaceId addPlace(std::string name) {
        const PlaceId id = placeNames_.size();
        placeNames_.push_back(std::move(name));
        marking_.emplace_back();
        return id;
    }

    TransitionId addTransition(TransitionDef def) {
        const TransitionId id = transitions_.size();
        transitions_.push_back(std::move(def));
        return id;
    }

    void addToken(PlaceId place, const Color& color, double readyDelay = 0.0) {
        marking_.at(place).push_back(TimedToken<Color>{
            color, clock_ + std::max(0.0, readyDelay), nextSequence_++});
        refreshTracking();
    }

    void clearPlace(PlaceId place) {
        marking_.at(place).clear();
        refreshTracking();
    }

    const TokenList& tokens(PlaceId place) const { return marking_.at(place); }
    const Marking& marking() const noexcept { return marking_; }
    std::size_t placeCount() const noexcept { return placeNames_.size(); }
    std::size_t transitionCount() const noexcept { return transitions_.size(); }
    const std::string& placeName(PlaceId place) const { return placeNames_.at(place); }
    const std::string& transitionName(TransitionId t) const { return transitions_.at(t).name; }
    double clock() const noexcept { return clock_; }

    void setClock(double time) {
        clock_ = time;
    }

    // Prochain instant d'événement parmi les liaisons structurellement franchissables.
    std::optional<double> nextEventTime() const {
        std::optional<double> earliest;
        for (const auto& tb : tracked_) {
            const double t = fireTimeOf(tb);
            if (!earliest.has_value() || t < *earliest) {
                earliest = t;
            }
        }
        return earliest;
    }

    // Indique si au moins une transition (hors transitions ignorées) est prête maintenant ou plus tard.
    bool hasAnyEnabledBinding(const std::vector<TransitionId>& ignored = {}) const {
        for (const auto& tb : tracked_) {
            if (std::find(ignored.begin(), ignored.end(), tb.transition) == ignored.end()) {
                return true;
            }
        }
        return false;
    }

    // Franchit toutes les transitions prêtes à l'instant courant (par priorité décroissante).
    std::vector<FiringRecord> fireAllReady() {
        std::vector<FiringRecord> records;
        while (auto rec = fireNextReady()) {
            records.push_back(std::move(*rec));
        }
        return records;
    }

    // Franchit une seule transition prête à clock_ (celle de plus haute priorité).
    std::optional<FiringRecord> fireNextReady() {
        refreshTracking();
        constexpr double kEps = 1e-9;
        const TrackedBinding* best = nullptr;

        for (const auto& tb : tracked_) {
            if (fireTimeOf(tb) > clock_ + kEps) {
                continue;
            }
            if (!best || isBetter(*best, tb)) {
                best = &tb;
            }
        }
        if (!best) {
            return std::nullopt;
        }
        return executeBinding(*best);
    }

    // Avance l'horloge jusqu'à targetTime en traitant les événements dans l'ordre chronologique.
    std::vector<FiringRecord> advanceTo(double targetTime) {
        std::vector<FiringRecord> allRecords;
        if (targetTime < clock_) {
            throw std::invalid_argument("L'horloge ne peut pas reculer.");
        }
        constexpr double kEps = 1e-9;
        while (true) {
            auto ready = fireAllReady();
            allRecords.insert(allRecords.end(), ready.begin(), ready.end());
            auto nextT = nextEventTime();
            if (!nextT.has_value() || *nextT > targetTime + kEps) {
                break;
            }
            clock_ = std::min(targetTime, std::max(clock_, *nextT));
        }
        clock_ = targetTime;
        auto readyAtEnd = fireAllReady();
        allRecords.insert(allRecords.end(), readyAtEnd.begin(), readyAtEnd.end());
        return allRecords;
    }

    void refreshTracking() {
        std::vector<TrackedBinding> updated;
        for (TransitionId tid = 0; tid < transitions_.size(); ++tid) {
            collectBindingsForTransition(tid, updated);
        }
        for (auto& tb : updated) {
            for (const auto& old : tracked_) {
                if (old.transition == tb.transition && old.tokenSequences == tb.tokenSequences) {
                    tb.enabledSince = old.enabledSince;
                    break;
                }
            }
        }
        tracked_ = std::move(updated);
    }

private:
    struct TrackedBinding {
        TransitionId transition = 0;
        std::vector<std::size_t> normalArcIndices;
        std::vector<std::size_t> boundTokenIndices;
        std::vector<std::uint64_t> tokenSequences;
        std::vector<Color> boundColors;
        double maxReadyTime = 0.0;
        double enabledSince = 0.0;
    };

    double fireTimeOf(const TrackedBinding& tb) const {
        const double delay = transitions_[tb.transition].delay;
        return std::max(tb.maxReadyTime, tb.enabledSince + delay);
    }

    bool isBetter(const TrackedBinding& current, const TrackedBinding& candidate) const {
        const int pCur = transitions_[current.transition].priority;
        const int pCand = transitions_[candidate.transition].priority;
        if (pCand != pCur) {
            return pCand > pCur;
        }
        if (candidate.transition != current.transition) {
            return candidate.transition < current.transition;
        }
        return candidate.tokenSequences < current.tokenSequences;
    }

    bool isTokenUsed(PlaceId place, std::size_t idx, const TrackedBinding& tb) const {
        const auto& inputs = transitions_[tb.transition].inputs;
        for (std::size_t k = 0; k < tb.boundTokenIndices.size(); ++k) {
            if (inputs[tb.normalArcIndices[k]].place == place && tb.boundTokenIndices[k] == idx) {
                return true;
            }
        }
        return false;
    }

    void collectBindingsForTransition(TransitionId tid, std::vector<TrackedBinding>& out) const {
        const auto& t = transitions_[tid];
        std::vector<std::size_t> normalArcs;
        for (std::size_t i = 0; i < t.inputs.size(); ++i) {
            if (t.inputs[i].kind == ArcKind::Normal) {
                normalArcs.push_back(i);
            }
        }
        TrackedBinding current;
        current.transition = tid;
        current.normalArcIndices = normalArcs;
        current.enabledSince = clock_;
        searchNormalBindings(tid, normalArcs, 0, current, out);
    }

    void searchNormalBindings(TransitionId tid,
                              const std::vector<std::size_t>& normalArcs,
                              std::size_t depth,
                              TrackedBinding& current,
                              std::vector<TrackedBinding>& out) const {
        const auto& t = transitions_[tid];
        if (depth == normalArcs.size()) {
            if (checkNonNormalAndGuard(t, current.boundColors)) {
                out.push_back(current);
            }
            return;
        }

        const auto& arc = t.inputs[normalArcs[depth]];
        const auto& placeTokens = marking_[arc.place];
        for (std::size_t idx = 0; idx < placeTokens.size(); ++idx) {
            if (isTokenUsed(arc.place, idx, current)) {
                continue;
            }
            const auto& tok = placeTokens[idx];
            if (arc.tokenFilter && !arc.tokenFilter(tok.color)) {
                continue;
            }
            const double prevReady = current.maxReadyTime;
            current.boundTokenIndices.push_back(idx);
            current.tokenSequences.push_back(tok.sequence);
            current.boundColors.push_back(tok.color);
            current.maxReadyTime = std::max(prevReady, tok.readyTime);

            searchNormalBindings(tid, normalArcs, depth + 1, current, out);

            current.boundTokenIndices.pop_back();
            current.tokenSequences.pop_back();
            current.boundColors.pop_back();
            current.maxReadyTime = prevReady;
        }
    }

    bool checkNonNormalAndGuard(const TransitionDef& t, const std::vector<Color>& boundColors) const {
        for (const auto& arc : t.inputs) {
            if (arc.kind == ArcKind::Test) {
                if (arc.placePredicate) {
                    if (!arc.placePredicate(boundColors, marking_)) {
                        return false;
                    }
                } else if (marking_[arc.place].empty()) {
                    return false;
                }
            } else if (arc.kind == ArcKind::Inhibitor) {
                if (arc.placePredicate) {
                    if (arc.placePredicate(boundColors, marking_)) {
                        return false;
                    }
                } else if (!marking_[arc.place].empty()) {
                    return false;
                }
            }
        }
        return !t.guard || t.guard(boundColors, marking_);
    }

    FiringRecord executeBinding(TrackedBinding chosen) {
        const auto& t = transitions_[chosen.transition];
        std::vector<std::pair<PlaceId, std::size_t>> toErase;
        for (std::size_t k = 0; k < chosen.normalArcIndices.size(); ++k) {
            const PlaceId p = t.inputs[chosen.normalArcIndices[k]].place;
            toErase.emplace_back(p, chosen.boundTokenIndices[k]);
        }
        std::sort(toErase.begin(), toErase.end(),
                  [](const auto& a, const auto& b) {
                      return (a.first != b.first) ? (a.first < b.first) : (a.second > b.second);
                  });
        for (const auto& item : toErase) {
            auto& list = marking_[item.first];
            list.erase(list.begin() + static_cast<std::ptrdiff_t>(item.second));
        }

        for (const auto& outArc : t.outputs) {
            auto produced = outArc.produce(chosen.boundColors, clock_);
            for (auto& tok : produced) {
                tok.sequence = nextSequence_++;
                marking_[outArc.place].push_back(std::move(tok));
            }
        }

        FiringRecord record{chosen.transition, t.name, clock_, std::move(chosen.boundColors)};
        refreshTracking();
        return record;
    }

    std::vector<std::string> placeNames_;
    std::vector<TransitionDef> transitions_;
    Marking marking_;
    std::vector<TrackedBinding> tracked_;
    double clock_ = 0.0;
    std::uint64_t nextSequence_ = 1;
};

} // namespace math
