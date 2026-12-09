#include "StateSpaceExplorer.hpp"

#include <algorithm>
#include <queue>
#include <set>

namespace math {

namespace {

bool isIgnored(PetriNet::TransitionId t,
               const std::vector<PetriNet::TransitionId>& ignored) {
    return std::find(ignored.begin(), ignored.end(), t) != ignored.end();
}

} // namespace

ExplorationReport StateSpaceExplorer::explore(const PetriNet& net,
                                              const ExplorationOptions& options) {
    ExplorationReport report;
    std::set<PetriNet::Marking> visited;
    std::queue<PetriNet::Marking> frontier;

    const auto& m0 = net.initialMarking();
    visited.insert(m0);
    frontier.push(m0);

    while (!frontier.empty()) {
        const PetriNet::Marking current = std::move(frontier.front());
        frontier.pop();
        ++report.statesExplored;

        if (options.invariant && !options.invariant(current)) {
            report.invariantViolated = true;
        }

        bool anyRelevantEnabled = false;
        for (PetriNet::TransitionId t = 0; t < net.transitionCount(); ++t) {
            if (!net.isEnabled(t, current)) {
                continue;
            }
            if (!isIgnored(t, options.ignoredForDeadlock)) {
                anyRelevantEnabled = true;
            }
            PetriNet::Marking next = net.fire(t, current);
            ++report.edgesExplored;

            if (visited.find(next) == visited.end()) {
                if (visited.size() >= options.maxStates) {
                    report.limitReached = true;
                    continue;
                }
                visited.insert(next);
                frontier.push(std::move(next));
            }
        }

        const bool relevant = !options.deadlockRelevant || options.deadlockRelevant(current);
        if (!anyRelevantEnabled && relevant) {
            report.deadlockMarkings.push_back(current);
        }
    }

    return report;
}

} // namespace math
