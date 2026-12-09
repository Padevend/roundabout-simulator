#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <queue>
#include <utility>
#include <vector>

namespace math {

// File à priorités avec préemption (ordonnancement des urgences, §8).
template <typename Task>
class PriorityScheduler {
public:
    struct Entry {
        Task task{};
        int priority = 0;
        std::uint64_t sequence = 0;
    };

    // Ajoute une tâche ; préempte la tâche active si priority > active.priority.
    bool enqueue(Task task, int priority) {
        Entry incoming{std::move(task), priority, nextSeq_++};
        if (!active_.has_value()) {
            active_ = std::move(incoming);
            return false;
        }
        if (incoming.priority > active_->priority) {
            queue_.push(std::move(*active_));
            active_ = std::move(incoming);
            return true;
        }
        queue_.push(std::move(incoming));
        return false;
    }

    bool hasActive() const noexcept { return active_.has_value(); }

    const Task* activeTask() const noexcept {
        return active_.has_value() ? &active_->task : nullptr;
    }

    int activePriority() const noexcept {
        return active_.has_value() ? active_->priority : 0;
    }

    std::optional<Task> completeActive() {
        if (!active_.has_value()) {
            return std::nullopt;
        }
        Task finished = std::move(active_->task);
        if (!queue_.empty()) {
            active_ = queue_.top();
            queue_.pop();
        } else {
            active_.reset();
        }
        return finished;
    }

    std::size_t pendingCount() const noexcept { return queue_.size(); }

    void clear() {
        active_.reset();
        while (!queue_.empty()) {
            queue_.pop();
        }
        nextSeq_ = 0;
    }

private:
    struct Compare {
        bool operator()(const Entry& a, const Entry& b) const noexcept {
            if (a.priority != b.priority) {
                return a.priority < b.priority;
            }
            return a.sequence > b.sequence;
        }
    };

    std::optional<Entry> active_;
    std::priority_queue<Entry, std::vector<Entry>, Compare> queue_;
    std::uint64_t nextSeq_ = 0;
};

} // namespace math
