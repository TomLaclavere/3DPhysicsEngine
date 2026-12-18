# 3DPE architecture

## Purpose and scope

A single-threaded rigid-body engine in C++23 for spheres, AABBs and finite planes, built as a
testbed for numerical accuracy and HPC performance work. The engine handles translation only:
`Object` has `torque` and `normal` fields, but no step updates orientation. It has three
integrators, three broad phases, analytical narrow-phase contacts and two collision-response
models. Precision is set at compile time: `decimal` is `double` or `float`
([precision.hpp](../lib/precision.hpp), CMake option `3DPE_USE_DOUBLE_PRECISION`). OpenMP, GPU and
MPI are not implemented yet ([ROADMAP.md](ROADMAP.md)).

## Modules

All engine code builds into the static library `3DPhysicsEngine` ([CMakeLists.txt](../CMakeLists.txt)).
Headers are in `lib/<module>/` and sources in `src/<module>/`.

| Module | Role | Key types / symbols |
| --- | --- | --- |
| `mathematics` | Fixed-size linear algebra | `Vector3D` (`std::array<decimal,3>`), `Matrix3x3` (row-major `std::array<decimal,9>`), `Quaternion`, `commonMaths::` |
| `objects` | Bodies and their geometry | `Object` (virtual base), `Sphere`, `AABB`, `Plane`, `Material` (loaded from YAML, presets in [data/materials/](../data/materials/)) |
| `collision` | Broad phase, narrow phase, impulse response | `BroadCollisionBrut`, `BroadCollisionGrid`, `BroadCollisionSweepPrune`, `BoundingSphereTest::isColliding`, `NarrowCollision::computeContact`, `Contact`, `reboundCollision`, `positionCorrection` |
| `world` | Configuration, forces, stepping, I/O | `PhysicsWorld`, `Config` (singleton, [config.hpp](../lib/world/config.hpp)), `Physics::` force functions ([physics.hpp](../lib/world/physics.hpp)), `Solver`, `BroadCollision`, `Derivative` |
| `utilities` | CLI parsing, timing, CSV records | `parseWords`, `Timer`, `MotionCSV` |

Front ends: the REPL [src/main.cpp](../src/main.cpp) (target `PhysicsEngine`, which reads
[src/config.yaml](../src/config.yaml) and then applies command-line overrides), the Qt GUI
[src/gui/](../src/gui/) (`SimulationThread` runs `PhysicsWorld` on a `QThread`, built only when Qt6
is found), and the raylib replay viewer [main_viewer.cpp](../src/viewer/main_viewer.cpp), which
reads the CSV output and does not link the engine.

## One simulation step: `PhysicsWorld::integrate()`

Source: [physicsWorld.cpp](../src/world/physicsWorld.cpp). `run()` calls `integrate()`
`Config::getMaxIterations()+1` times, and each iteration then calls `saveMotionCSV(time)`.

1. **Broad phase.** `updateBroadPhase()` calls `std::visit` on `broadPhase` and `update(objects)`
   on the active implementation, which produces sorted candidate pairs `(i, j)` with `i < j`. These
   are indices into `objects`. All three implementations filter candidates with
   `Object::checkCollision`, a bounding-volume test.
2. **Branch on `Config::getSimplifiedCollision()`.**
   - **Impulse mode (the default).** The step zeroes accelerations, then `applyGravityForces()`,
     then `solveCollisions()`. For each pair, `computeCollision` (narrow phase) is followed by
     `reboundCollision`, which corrects positions with percent 0.8 and slop 0.01 and applies a
     restitution impulse. The solver runs last.
   - **Force mode.** Euler zeroes accelerations and calls `applyGravityForces()` and
     `applyContact()`. Each pair gets `Physics::computeContactForce` (spring, damping and Coulomb
     friction), applied as +F on one body and -F on the other. The solver runs after that. Verlet
     and RK4 call `computeAccelerations()` at each stage instead, which runs the same pipeline.
3. **Integrate.** The three solvers are `integrateEuler` (semi-implicit, per object),
   `integrateVerlet` (velocity Verlet, which evaluates accelerations twice) and `integrateRK4`
   (four evaluations). Fixed objects (`isFixed()`) are skipped throughout.

Narrow-phase dispatch is a `switch` on `getType()` followed by `static_cast`, for example in
`Sphere::computeCollision` ([sphere.cpp](../src/objects/sphere.cpp)). It does not use double
virtual dispatch or `dynamic_cast`. See also [simulation-loop diagram](diagrams/simulation-loop-light.svg).

## Data layout and memory ownership

- **Array of structures, accessed through pointers.** `PhysicsWorld::objects` is a
  `std::vector<Object*>`, and each body is a separate heap allocation of a polymorphic class.
  Measured with g++ 15 in double precision: `sizeof(Object)` is 296 bytes and `sizeof(Plane)` is 360.
  Each object holds 7 `Vector3D`s, a `Material` with a `std::string`, a `std::string name` and a
  vptr. A step that reads positions therefore chases one pointer per body and loads a 296-byte
  footprint for 24 bytes of position.
- **Ownership.** `addObject(Object*)` takes ownership and assigns `id = nextObjectId++`.
  `removeObject`, `clearObjects()` and `~PhysicsWorld` all call `delete`. Callers pass `release()`d
  `unique_ptr`s, as in `buildScene` in [scenario.hpp](../benchmarks/performance/scenario.hpp).
  `PhysicsWorld` cannot be copied because it holds `std::ofstream` members.
- **Per-step buffers.** Broad-phase `pairs`, grid `cells`, sweep-and-prune `intervals` and Verlet's
  `prevAcc` and `nextAcc` are members that are cleared and refilled each step, so their capacity
  is reused. `integrateRK4` allocates six `std::vector`s on every call.
- **Global state.** `Config::get()` is a process-wide singleton, and `PhysicsWorld` keeps a reference
  to it.
- **I/O.** `MotionCSV` snapshots are buffered and written to disk every `FLUSH_EVERY = 500`
  records, producing one `motion_object_N.csv` per body plus `objects.csv` in `output/CSV`.

## Performance-relevant design choices

- **Broad phase chosen at runtime, without virtual calls.** `using BroadPhase = std::variant<...>`
  ([physicsWorld.hpp](../lib/world/physicsWorld.hpp)); only the selected alternative is
  constructed (`resetBroadPhase`).
  - Brut force: O(N²).
  - Grid: an `unordered_map<CellKey, vector<size_t>>` with Teschner hashing. Cell size is twice the
    largest size component in the scene, so a wide spread of object sizes degrades it
    ([broad_collision_grid.cpp](../src/collision/broad_collision_grid.cpp)).
  - Sweep and prune: chooses the axis with the highest variance on every step, then sorts
    bounding-sphere intervals ([broad_collision_sweep_prune.cpp](../src/collision/broad_collision_sweep_prune.cpp)).
- **The broad phase runs once per step,** even when Verlet or RK4 evaluate forces several times.
- **Small value types.** Math types are `constexpr` and stored in `std::array`. There are no
  explicit SIMD intrinsics or `alignas`; vectorisation is left to the compiler.
- **Build flags.** The library always compiles with `-g -fno-omit-frame-pointer` (so profilers can
  name functions) and warnings treated as errors. Benchmarks compare two reference profiles from
  [profiles.sh](../benchmarks/performance/profiles.sh):
  - scalar: `-O2 -fno-tree-vectorize -fno-inline`
  - optimised: `-O3 -march=native`

## How benchmarks are run

- **Performance.** [scripts/benchmark.sh](../scripts/benchmark.sh) builds both profiles into
  `build/benchmark_{scalar,optimised}` and runs the `Performance` binary
  ([benchmark.cpp](../benchmarks/performance/benchmark.cpp)) over two sweeps:
  - number of objects, for each broad phase (solver Verlet, dt = 1e-3, Brut capped at N = 2000);
  - dt, for each solver (Brut, N = 100).

  Each run is pinned to one P-core with `taskset` and uses the `performance` CPU governor
  (`bench_cpu` and `set_performance_governor` in profiles.sh). The scene is a seeded random cloud
  of spheres (`makeCloud`, seed 42) and the timed region is `runSteps`, both in scenario.hpp,
  which the Google Benchmark build ([gbench.cpp](../benchmarks/performance/gbench.cpp), option
  `3DPE_BUILD_GBENCH`) also uses. Results go to `benchmarks/performance/results*/benchmark.csv`,
  and [benchmark_analysis.py](../benchmarks/performance/benchmark_analysis.py) turns them into plots
  and a PDF. Reported GFLOP/s are an analytical estimate (`estimateFlopsPerStep`), computed only
  for Brut in impulse mode.
- **Profiling.** [scripts/profile.sh](../scripts/profile.sh) runs the perf, MAQAO and MALT scripts
  under `benchmarks/performance/*/`. Reference outputs are in
  [benchmarks/performance/baseline/](../benchmarks/performance/baseline/).
- **Physics validation.** [scripts/physics_benchmark.sh](../scripts/physics_benchmark.sh) runs
  four scenarios in `benchmarks/physics/`: Free_Fall, Bouncing, Bouncing_Conservative and
  Contact_Forces. All four measure energy drift, and Free_Fall also measures contact-time error. Each scenario's notebook
  then produces its report. Details are in [benchmark.md](benchmark.md).

## Known issues and open questions

1. **Stale pairs in force mode (known issue, next on the roadmap).** Verlet and RK4 run the
   narrow phase and contact forces at their later stages with the pair list from the
   start-of-step positions, so a contact that begins during the step gets no force at those
   stages. See Phase 6 in [ROADMAP.md](ROADMAP.md).
2. **Contact normal orientation.** Every `NarrowCollision::computeContact` overload orients the
   normal from `contact.B` toward `contact.A`. The swapped overloads (for example
   `computeContact(const Plane&, const Sphere&, ...)`) make `contact.A` the second argument, so
   consumers re-orient the normal against their own `(A, B)` order: `reboundCollision`,
   `positionCorrection` and `Physics::computeNormalForces`.
3. **Reserved for future use.** The `force`/`torque` accumulators (`applyForce`, `applyTorque`) are
   kept for angular dynamics (Phase 8 in ROADMAP.md). `Object::integrate(dt)` is still not
   called by `PhysicsWorld`; its purpose is not documented.
