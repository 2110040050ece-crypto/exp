#include "event_history.h"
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

void EventHistory::apply(const Policy& policy) {
    if (!policy) throw std::invalid_argument("policy must not be empty");
    for (auto it = records_.begin(); it != records_.end();) {
        const Retention action = policy(it->second);
        if (action == Retention::Discard) {
            it = records_.erase(it);
            continue;
        }
        if (action == Retention::Archive) it->second.archived = true;
        ++it;
    }
}

}  // namespace genesis
