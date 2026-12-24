#pragma once
#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace genesis {

enum class EventClass { Major, Minor };
enum class Retention { Keep, Archive, Discard };

struct EventRecord {
    std::uint64_t id;
    std::chrono::milliseconds time;  // simulation time
    EventClass category;
    bool archived = false;
};

// Storage of records. Says nothing about who remembers an event.
class EventHistory {
public:
    using Policy = std::function<Retention(const EventRecord&)>;
    EventHistory() = default;
    // Not assignable: an older value would move ID allocators backwards.
    EventHistory& operator=(const EventHistory&) = delete;
    EventHistory& operator=(EventHistory&&) = delete;

    // Returns nullopt only when the ID space is exhausted; IDs never wrap.
    // Allocation failure throws and consumes no ID.
    std::optional<std::uint64_t> append(std::chrono::milliseconds time, EventClass category);
    std::vector<EventRecord> records() const;  // ordered by time, then ID
    // Records with from <= time <= to, in the same order. Empty if from > to.
    std::vector<EventRecord> recordsBetween(std::chrono::milliseconds from,
                                            std::chrono::milliseconds to) const;
    // The stored record with this ID, archived or not; nullopt if there is none.
    // Searches linearly.
    std::optional<EventRecord> find(std::uint64_t id) const;
    // Nothing happens unless this is called. The policy is asked about every
    // record present at the start, before any is changed, so if it (or an
    // allocation) throws, apply changes nothing. Changes the policy itself
    // makes to this history are not undone; records it appends are not asked
    // about in the same call.
    void apply(const Policy& policy);

private:
    friend struct EventHistoryTestAccess;
    friend class WorldSnapshot;
    friend class WorldState;
    EventHistory(const EventHistory&) = default;  // only as part of WorldState
    std::map<std::pair<std::chrono::milliseconds, std::uint64_t>, EventRecord> records_;
    std::uint64_t nextId_ = 1;  // 0 means exhausted
};

}  // namespace genesis
