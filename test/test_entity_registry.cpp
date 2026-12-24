#include <cstdlib>
#include <iostream>
#include <limits>
#include <new>
#include <type_traits>
#include "../engine/world/entity_registry.h"

namespace { bool g_failAlloc = false; }
void* operator new(std::size_t n) {
    if (!g_failAlloc) if (void* p = std::malloc(n)) return p;
    throw std::bad_alloc{};
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

namespace genesis {
struct EntityRegistryTestAccess {
    static void setNext(EntityRegistry& r, std::uint64_t v) { r.next_ = v; }
};
}

static_assert(!std::is_constructible_v<genesis::EntityId, std::uint64_t>);

int main() {
    using namespace genesis;
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        if (!ok) { std::cerr << "FAIL: " << what << '\n'; ++failures; }
    };
    EntityRegistry r;
    check(!EntityId{}.isValid() && !r.contains({}) && !r.remove({}), "default ID rejected");
    const EntityId a = *r.create(), b = *r.create();
    check(a.isValid() && a.value() == 1 && b.value() == 2, "fresh increasing IDs");
    check(r.contains(a) && r.contains(b), "live IDs contained");
    check(r.remove(a) && !r.contains(a) && !r.remove(a), "remove once only");
    check(r.create()->value() == 3, "removed ID not reused");

    EntityRegistry other;
    check(!other.remove(b) && !other.contains(b), "unknown ID rejected");

    bool threw = false;
    g_failAlloc = true;
    try { r.create(); } catch (const std::bad_alloc&) { threw = true; }
    g_failAlloc = false;
    check(threw && r.create()->value() == 4, "failed allocation consumes no ID");

    constexpr auto kMax = std::numeric_limits<std::uint64_t>::max();
    EntityRegistryTestAccess::setNext(r, kMax);
    const auto last = r.create();
    check(last && last->value() == kMax, "final ID allocated");
    check(!r.create() && !r.create(), "exhausted registry returns nullopt");
    return failures ? 1 : 0;
}
