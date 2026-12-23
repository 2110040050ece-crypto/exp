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
  - `std::size_t systemCount() const;`
- Status: Implemented, hardened with snapshot iteration, and verified with CTest.

### Entry Point (`main.cpp`)
- Clock smoke-test code removed.
- Now initializes `SimulationClock` and `SimulationLoop`, starts the clock, executes a bounded initial tick (`kInitialTicks = 1`), stops the clock, and prints the final tick count and elapsed milliseconds.

### Tests (`test/test_simulation_loop.cpp`)
Covers:
- Rejecting empty callbacks (`std::invalid_argument`)
- `step()` honoring `NotStarted`, `Running`, `Paused`, `Resumed`, and `Stopped` states
- Deterministic registration-order execution
- Bounded `run(maxTicks)`, `run(0)`, early stop on mid-run `pause()` / `stop()`, and calls after `stop()`
- Registering a new system during a tick (starts on next tick)
- Forcing `systems_` reallocation from inside an executing capturing callback (snapshot safety regression test)

---

## 5. Summary of Recent Changes

1. **`engine/core/simulation_loop.cpp`:** Replaced index-based iteration over `systems_` with iteration over a local copy snapshot (`const std::vector<UpdateCallback> snapshot = systems_;`) to prevent callback invalidation on vector reallocation.
2. **`test/test_simulation_loop.cpp`:** Added `testAddSystemDuringExecutionTriggersReallocationSafely()`.
3. **`main.cpp`:** Converted from clock smoke-test driver into the minimal simulation entry point.
4. **`CMakeLists.txt`:** Verified all source and test files are already included; no edits required.
5. **`PROJECT_CONTEXT.md`:** Added this architecture and status record.

Unchanged by design: `simulation_clock.h`, `simulation_clock.cpp`, clock state transitions, `SimulationLoop` public API, and C++20 configuration.

---

## 6. Build & Test

```bash
cmake -S . -B build
cmake --build build
./build/genesis
ctest --test-dir build --output-on-failure
```

Verified on `g++ 13.3.0` / `cmake 3.28.3` with `-Wall -Wextra -Wpedantic -fsanitize=address,undefined -g` (0 warnings, 0 sanitizer errors, `1/1` CTest passed). Not yet re-run on `G++ 15.2.0` / `CMake 4.2.3`.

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
