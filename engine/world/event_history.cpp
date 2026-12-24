#include "event_history.h"
#include <cstddef>
#include <stdexcept>

namespace genesis {

std::optional<std::uint64_t> EventHistory::append(std::chrono::milliseconds time,
                                                  EventClass category) {
    if (nextId_ == 0) return std::nullopt;
    records_.emplace(std::pair{time, nextId_}, EventRecord{nextId_, time, category});
    return nextId_++;
}

std::vector<EventRecord> EventHistory::records() const {
    std::vector<EventRecord> out;
    for (const auto& [key, record] : records_) out.push_back(record);
    return out;
}

std::vector<EventRecord> EventHistory::recordsBetween(std::chrono::milliseconds from,
                                                      std::chrono::milliseconds to) const {
    std::vector<EventRecord> out;
    for (auto it = records_.lower_bound({from, 0});
         it != records_.end() && it->first.first <= to; ++it) {
        out.push_back(it->second);
    }
    return out;
}

std::optional<EventRecord> EventHistory::find(std::uint64_t id) const {
    for (const auto& [key, record] : records_) {
        if (key.second == id) return record;
    }
    return std::nullopt;
}

void EventHistory::apply(const Policy& policy) {
    if (!policy) throw std::invalid_argument("policy must not be empty");

    // Ask first. The policy sees a copy, so it may safely use this history.
    const std::vector<EventRecord> asked = records();
    std::vector<Retention> actions;
    actions.reserve(asked.size());
    for (const auto& record : asked) actions.push_back(policy(record));

    // Nothing below can throw.
    for (std::size_t i = 0; i < asked.size(); ++i) {
        if (actions[i] == Retention::Keep) continue;
        const auto it = records_.find({asked[i].time, asked[i].id});
        if (it == records_.end()) continue;
        if (actions[i] == Retention::Discard) {
            records_.erase(it);
        } else {
            it->second.archived = true;
        }
    }
}

}  // namespace genesis
