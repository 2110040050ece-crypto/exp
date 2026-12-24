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
    // Returns nullopt only when the ID space is exhausted; IDs never wrap.
    // Allocation failure throws and consumes no ID.
    std::optional<std::uint64_t> append(std::chrono::milliseconds time, EventClass category);
    std::vector<EventRecord> records() const;  // ordered by time, then ID
    void apply(const Policy& policy);          // nothing happens automatically

private:
    friend struct EventHistoryTestAccess;
    friend class WorldSnapshot;
    std::map<std::pair<std::chrono::milliseconds, std::uint64_t>, EventRecord> records_;
    std::uint64_t nextId_ = 1;  // 0 means exhausted
};

}  // namespace genesis
