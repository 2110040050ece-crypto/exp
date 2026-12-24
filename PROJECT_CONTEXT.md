# Project Genesis — Shared Context & Architecture Record

## 1. Overview

Project Genesis (working directory originally named `ProjectGensis`) is an incremental C++20 autonomous fantasy universe simulation.

**Golden Rule:** Build the engine first. Let the universe and mythology develop gradually.

Long-term vision includes stars, planets, moons, climate, primordial gods, Primordial Mana and Dark Mana, rule-governed magic, evolving life, intelligent agents, civilizations, warfare, and persistent world history. The user acts as observer, creator, and intervener.

---

## 2. Technology Stack

| Component | Target / Local | VM Verification Environment |
|---|---|---|
| Language | C++20 | C++20 |
| Compiler | G++ 15.2.0 | G++ 13.3.0 |
| Build system | CMake 4.2.3 (`min 3.20`) | CMake 3.28.3 |
| Future scripting | Python (planned) | — |
| Dependencies | Standard library only | Standard library only |

---

## 3. Repository Structure

```text
.
├── .gitignore
├── CMakeLists.txt
├── PROJECT_CONTEXT.md
├── main.cpp
├── engine/
│   └── core/
│       ├── simulation_clock.h
│       ├── simulation_clock.cpp
│       ├── simulation_loop.h
│       └── simulation_loop.cpp
└── test/
    └── test_simulation_loop.cpp
```

Executable target: `genesis`  
Test target: `test_simulation_loop` (CTest name: `simulation_loop`)

---

## 4. Architecture & Completed Components

### `SimulationClock` (`engine/core/simulation_clock.h`, `.cpp`)
- Tracks simulated time in integer milliseconds (`std::chrono::milliseconds`) to avoid floating-point drift.
- Fixed timestep (default `std::chrono::seconds{1}`); rejects non-positive timesteps with `std::invalid_argument`.
- State machine: `NotStarted → Running → Paused → Running → Stopped` (a stopped clock cannot restart).
- Public API (`namespace genesis`):
  - `using Duration = std::chrono::milliseconds;`
  - `enum class State { NotStarted, Running, Paused, Stopped };`
  - `explicit SimulationClock(Duration step = std::chrono::seconds{1});`
  - `void start(); void pause(); void resume(); void stop();`
  - `Duration tick();` (returns `Duration::zero()` when not running)
  - `State state() const; Duration elapsed() const; std::uint64_t tickCount() const;`
- Status: Complete and unchanged.

### `SimulationLoop` (`engine/core/simulation_loop.h`, `.cpp`)
- Kept separate from `SimulationClock`; holds a non-owning `SimulationClock&`.
- Stores ordered system callbacks (`std::vector<std::function<void(Duration)>>`).
- Rejects empty callbacks with `std::invalid_argument`.
- Passes the `Duration` returned by `clock_.tick()` to each callback so variable timesteps can be added later without changing system signatures.
- **Snapshot iteration:** `step()` copies `systems_` to a local snapshot before invoking callbacks so callbacks remain valid even if a running system registers another system and triggers vector reallocation. Newly registered systems begin running on the next tick.
- Public API (`namespace genesis`):
  - `using Duration = SimulationClock::Duration;`
  - `using UpdateCallback = std::function<void(Duration)>;`
  - `explicit SimulationLoop(SimulationClock& clock);`
  - `void addSystem(UpdateCallback system);`
  - `bool step();`
  - `std::size_t run(std::size_t maxTicks);`
  - `std::size_t runContinuous(const std::function<bool()>& shouldStop, Duration realTimeInterval = Duration::zero());`
  - `std::size_t systemCount() const;`
- **Continuous mode behavior:**
  - Keeps `run(maxTicks)` unchanged for bounded deterministic execution and tests.
  - Rejects empty `shouldStop` predicates and negative `realTimeInterval` values with `std::invalid_argument`.
  - Uses `std::chrono::steady_clock` and `std::this_thread::sleep_until` when `realTimeInterval > 0`, keeping wall-clock pacing separate from `SimulationClock`'s fixed simulation timestep. Resyncs to `now` if an iteration falls behind schedule instead of bursting catch-up ticks.
  - Exits immediately when `shouldStop()` returns `true`, or when the clock is `NotStarted` or `Stopped`.
  - When `Paused`: exits cleanly if `realTimeInterval == 0` (prevents busy-waiting); if `realTimeInterval > 0`, sleeps without advancing simulated time so external code or the predicate can resume or stop cleanly.
  - Design trade-off: single-threaded with `std::this_thread::sleep_until` avoids threads and external dependencies; shutdown latency after a stop signal is up to one `realTimeInterval` on libstdc++ (`nanosleep` restarts on `EINTR`).
- Status: Implemented, hardened with snapshot iteration and continuous run mode, and verified with CTest.

### Entry Point (`main.cpp`)
- Clock smoke-test code removed.
- Registers a minimal demonstration system counting and printing each tick update with `dt_ms` (flushed per line).
- Uses `SimulationLoop::runContinuous` paced at `1000 ms` with async-signal-safe `SIGINT`/`SIGTERM` handling (`volatile std::sig_atomic_t`) so the simulation runs without a hard-coded tick limit until stopped cleanly.

### Tests (`test/test_simulation_loop.cpp`)
Covers:
- Rejecting empty callbacks (`std::invalid_argument`)
- `step()` honoring `NotStarted`, `Running`, `Paused`, `Resumed`, and `Stopped` states
- Deterministic registration-order execution
- Bounded `run(maxTicks)`, `run(0)`, early stop on mid-run `pause()` / `stop()`, and calls after `stop()`
- Registering a new system during a tick (starts on next tick)
- Forcing `systems_` reallocation from inside an executing capturing callback (snapshot safety regression test)
- `runContinuous` validation (empty predicate, negative interval), `NotStarted`/`Stopped` immediate exit, predicate termination, unpaced pause/stop handling, and paced pause/resume with decoupled simulation timestep vs. wall-clock interval

---

## 5. Summary of Recent Changes

1. **`engine/core/simulation_loop.h` & `.cpp`:** Added `runContinuous(shouldStop, realTimeInterval)` while keeping `run(maxTicks)` unchanged (resolves Issue #1).
2. **`main.cpp`:** Switched from the 3-tick bounded demo to `runContinuous` with `SIGINT`/`SIGTERM` clean shutdown and `1000 ms` wall-clock pacing.
3. **`test/test_simulation_loop.cpp`:** Added 5 test functions covering `runContinuous` validation, states, stop/pause semantics, and `steady_clock` pacing.
4. **`PROJECT_CONTEXT.md`:** Updated documentation to match current code (also fixed the stale `kInitialTicks = 1` note).

Unchanged by design: `simulation_clock.h`, `simulation_clock.cpp`, clock state transitions, `SimulationLoop::run(maxTicks)`, `CMakeLists.txt`, and C++20 configuration.

---

## 6. Build & Test

```bash
cmake -S . -B build
cmake --build build
./build/genesis        # runs continuously; press Ctrl+C to stop cleanly
ctest --test-dir build --output-on-failure
```

Verified on `g++ 13.3.0` / `cmake 3.28.3` with `-Wall -Wextra -Wpedantic` and sanitizers (`-fsanitize=address,undefined -g`). Not yet re-run on `G++ 15.2.0` / `CMake 4.2.3`.

---

## 7. Agreed Cosmology (Summary)

- **Primordial state:** Unknown, even to the primordial gods.
- **Primordial gods:**
  - **God of Life** — creation, life, birth, growth; associated with **Primordial Mana**.
  - **God of Death** — death, destruction, endings, decay; associated with **Dark Mana**.
- **Awakening:** Simultaneous; neither precedes the other; initially encounter nothing; discover Mana and Dark Mana later.
- **Important rule:** Dark Mana and Death are not automatically evil.
- **Previous Mahayuga:** Possibility only; nothing confirmed.
- **Inspiration:** Selected structural inspiration from Hindu cosmology (cycles, multiple gods), independent fictional universe.

---

## 8. Unresolved Decisions (Do Not Finalize Prematurely)

- Origin of Primordial Mana and Dark Mana
- Relationship between the primordial gods
- Nature of corruption
- Whether a previous Mahayuga existed
- How additional gods emerge
- Exact rules of magic and physical laws

---

## 9. Planned Future Modules (Not Implemented)

1. Core Engine expansion (scheduling / time scale as needed)
2. Entity and component architecture
3. World-state management
4. Persistence
5. Cosmology system
6. Mana system
7. Artificial life & evolution
8. Intelligent agents
9. Civilizations & history
10. Rendering & interaction

## Architecture: one universe, two persistent stores (owner decision, 2026-12-24)

There is exactly one universe and one live `WorldState`. It has two distinct persistence systems, each with its own save file. They must not be merged.

| Store | Holds | Written |
|---|---|---|
| World Snapshot | The complete world state at a capture point, including the Event History state at that moment | On capture: manual at any time; automatic is off by default and, when enabled, once per Running to Paused transition |
| Event History | Major and minor event records, with retention, archival and discard | Maintained independently of snapshot capture |

**Restoring a snapshot rolls Event History back to match it exactly.** Events created after the capture leave the active timeline, and records, archival status and other metadata return to their captured values. Issued event IDs are never reused, including IDs of records removed by the rollback.

**Status: neither save file is implemented.** `EventHistory` and `WorldSnapshot` are in memory only. Persistence needs its own approved design, which must cover:
- A durable universe identity. Snapshot ownership is tied to the in-memory `WorldState` instance, so after a restart no earlier snapshot could be restored without one.
- Saving the ID high-water marks durably and applying them on load. A snapshot holds the allocators as they were at capture, so loading an older one into a new process from that alone would reissue IDs.
- Rewriting the Event History file on rollback so its active timeline matches the restored snapshot, consistently even if the program stops partway.
- Whether rolled-back events are kept anywhere outside the active timeline (undecided).

## EntityRegistry (Issue #4)
`engine/world/`: strong `EntityId` (0 invalid) and identity-only `EntityRegistry` with `create`, `contains`, `remove`. IDs are never reused. Tests: `entity_registry`, `entity_registry_alloc`.

Guarantees covered by tests: a failed allocation in `create` throws and consumes no ID (`entity_registry_alloc`); the last ID (`UINT64_MAX`) is issued once, after which `create` returns `nullopt` without wrapping or reuse (`entity_registry`).

Verification of the code at `9c5ddd8`, 2026-12-24 (CMake 3.28.3, full build and CTest, `-Wall -Wextra -Wpedantic -Werror`):

| Compiler | Build | Result |
|---|---|---|
| g++ 13.3.0 | ASan/UBSan (`-fno-sanitize-recover=all`) | 3/3 passed |
| g++ 13.3.0 | no sanitizers | 3/3 passed |
| clang++ 18.1.3 | no sanitizers | 3/3 passed |

Not run: g++ 15, CMake 4.x, Clang with sanitizers (runtime not installed).

Changed files for Issue #4: `CMakeLists.txt`, `PROJECT_CONTEXT.md`, `engine/world/entity_identity.h`, `engine/world/entity_registry.h`, `engine/world/entity_registry.cpp`, `test/test_entity_registry.cpp`, `test/test_entity_registry_alloc.cpp`.

## WorldState (Issue #5)
Owns one `EntityRegistry`; `main` constructs the single instance. Systems receive it by explicit capture in their callback (`const` reference when read-only). Test: `world_state`.

## EventHistory (Issue #6)
Record store owned by `WorldState` and reached through `events()` (mutable or `const`): ID, simulation time, major/minor, archived flag; policy-driven retention, no payload or durations. IDs are never reused; `append` returns `nullopt` when they run out. Retrieval: `records()`, `find(id)` and `recordsBetween(from, to)` (inclusive), ordered by time then ID. `apply` asks the policy about every record before changing any, so a throwing policy leaves its records unchanged. Test: `event_history`.

## World snapshots (Issue #7)
In-memory `WorldSnapshot` and `SnapshotController`. A snapshot holds all current `WorldState` data: live ordinary entities, event records (including archived status) and both ID allocators. `restoreTo` replaces the live entities and event records, so anything added after the capture is removed, and anything removed, archived or discarded after it is brought back to its captured state. Each `WorldState` owns a unique opaque identity token; snapshots preserve that token. `restoreTo` accepts only the exact source `WorldState` instance and throws `std::invalid_argument` before mutation for any other world. Tests verify that rejected restores preserve target entities, events and both allocators. Neither allocator moves backwards, and an exhausted one stays exhausted. Clock elapsed time and tick count are recorded as metadata and never restored. Auto capture is off by default; when on, one per Running to Paused transition. Manual capture is always available. During a `SimulationLoop` tick, captures wait until all systems finish; if a tick throws, pending and later captures are refused.

Current limitation: failed ticks are permanent for that clock, so partial direct mutations may remain. This is not the target transaction model; before systems are allowed to mutate `WorldState` directly in the full engine, tick updates must move to staged requests and an atomic validate/commit boundary that discards uncommitted changes on failure. Recovery: copy a snapshot taken before the failure, call `restoreTo` on the same `WorldState` (issued IDs are not reused), then create a new clock, loop (register systems again) and controller. This does not restore the clock time or any state held outside `WorldState`, and with auto capture off there may be no snapshot to use. The code does not enforce the restore step. If building a snapshot throws, the exception propagates (from `step()` for a deferred capture), the tick is not marked failed, and `missedCaptures()` counts the lost requests; they are not retried. This differs from a failed tick: when a system throws, pending automatic and manual requests are intentionally discarded, `missedCaptures()` does not change, and `updateFailed()` is true (even though `capture()` had returned true). Snapshot format version is `version()` (currently 1; in memory only). The controller owns the clock's single pause observer and refuses to replace another. Retention runs only when `applyRetention` is called; its policy may capture, and those snapshots are kept. A temporary `WorldState` cannot be given to a controller. Test: `world_snapshot`.

`WorldState`, `EntityRegistry` and `EventHistory` cannot be assigned, moved, swapped or copied by ordinary code, so `restoreTo` is the only public way to put captured state into an existing world. Only `WorldSnapshot` copies a `WorldState`; snapshot copies share that immutable state. C++ cannot stop deliberate workarounds such as destroying and reconstructing the object in place.
