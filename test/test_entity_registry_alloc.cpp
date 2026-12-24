// Separate executable: replacing global operator new affects the whole program.
// The full set of unaligned forms is replaced, so that every allocation and
// release uses malloc/free, with or without sanitizers.
#include <cstdlib>
#include <iostream>
#include <new>
#include "../engine/world/entity_registry.h"

namespace {
bool g_failAlloc = false;
void* allocate(std::size_t n) noexcept {
    return g_failAlloc ? nullptr : std::malloc(n ? n : 1);
}
void* allocateOrThrow(std::size_t n) {
    if (void* p = allocate(n)) return p;
    throw std::bad_alloc{};
}
}  // namespace

void* operator new(std::size_t n) { return allocateOrThrow(n); }
void* operator new[](std::size_t n) { return allocateOrThrow(n); }
void* operator new(std::size_t n, const std::nothrow_t&) noexcept { return allocate(n); }
void* operator new[](std::size_t n, const std::nothrow_t&) noexcept { return allocate(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { std::free(p); }

int main() {
    genesis::EntityRegistry registry;
    const auto first = registry.create();

    bool threw = false;
    g_failAlloc = true;
    try {
        registry.create();
    } catch (const std::bad_alloc&) {
        threw = true;
    }
    g_failAlloc = false;

    const auto next = registry.create();
    const bool ok = threw && first && next && next->value() == first->value() + 1;
    if (!ok) std::cerr << "FAIL: allocation failure must throw and consume no ID\n";
    return ok ? 0 : 1;
}
