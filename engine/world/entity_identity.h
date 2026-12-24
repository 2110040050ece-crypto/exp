#pragma once
#include <cstdint>

namespace genesis {

// Permanent identity of an ordinary entity. Zero is reserved as invalid.
class EntityId {
public:
    constexpr EntityId() noexcept = default;
    constexpr bool isValid() const noexcept { return value_ != 0; }
    constexpr std::uint64_t value() const noexcept { return value_; }
    friend constexpr bool operator==(EntityId, EntityId) noexcept = default;

private:
    friend class EntityRegistry;
    explicit constexpr EntityId(std::uint64_t value) noexcept : value_(value) {}
    std::uint64_t value_ = 0;
};

}  // namespace genesis
