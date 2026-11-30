# Soft Physics Engine Prototype

## Project goal

This project is an experiment in building a 3D game engine with a strong focus on
soft-body collision and deformation. The intended first game is a boxing game
with two fighters, wearables, and a boxing ring. Longer term, the engine should
support grappling and no-rules MMA mechanics.

The important gameplay goal is contact that changes the shape and motion of a
body: a glove should compress a torso on impact, and later grappling should
produce sustained squeezing and deformation. The target is a playable 60 FPS
game, but performance will be measured and improved as the simulation grows.

## Current state

The project now has a first physics and deformation proof of concept. The
Windows test bed currently:

- Opens an SDL window and renders through a Direct3D 12 adapter.
- Loads the configured GLB surface mesh (the default is
  `assets/meshes/RegionalTorsoTest.glb`) and discovers any `Region_*` volume
  meshes for material assignment. The `x64-debug-genesis9` user preset selects
  the full Genesis 9 export for import and performance experiments; its current
  export has no engine physics maps or region volumes, and the loader uses only
  the `Genesis9.Shape` base mesh.
- Creates a simple red sphere in code to stand in for a glove.
- Applies world gravity to the deformable torso; the scripted glove is kinematic
  and ignores gravity.
- Animates a fixed straight punch by default; press **R** to toggle a seeded
  sequence of straight punches, left/right hooks, uppercuts, and overhands.
- Varies impact locations, approach vectors, attack styles, and force in
  randomized mode. Each run receives a fresh random seed, and **T** resets the
  torso without restarting the random sequence.
- Randomizes each randomized punch's impact force from 0 to 1 N; that setting
  also scales its impact impulse, while the fixed straight punch keeps its
  baseline strength.
- Lets you move the test camera with **WASD** and rotate it with the **arrow keys**.
- Uses a fixed 120 Hz simulation step while rendering through the D3D12 adapter.
- Detects glove contact against the current deforming torso triangles and
  applies a non-penetration constraint during the XPBD solve.
- Keeps normal and tangential impact impulses, so punch speed and direction
  affect both the local deformation and the torso's motion.
- Applies configurable world gravity to movable soft-body vertices. The torso
  starts with temporary lower-body support, releases it above a configurable
  impact impulse, and remains constrained by a simple floor plane.
- Welds coincident render vertices into a simulation surface, creates a simple
  center-fan tetrahedral volume, and solves edge-length and volume constraints
  with XPBD.
- Samples the imported abdomen and chest region volumes and resolves their
  `material_id` values through `assets/physics/materials.csv`. Press **M** to
  color approximate surface coverage for inspection. The sample material values
  are starting points for tuning, not measured biological properties.
- Applies a localized contact force to nearby body vertices and updates the
  rendered mesh positions and normals.
- Exposes the engine through a DLL entry point, separate from the test-bed
  executable.

### Testbed controls

- **W / A / S / D** — move the camera forward, left, backward, and right.
- **Arrow keys** — rotate the camera view (left/right yaw, up/down pitch).
- **R** — toggle randomized punch profiles. The selected mode is used when
  the next punch profile is queued; the test bed reports the new mode in the
  console.
- **M** — toggle material debug colors (blue for soft tissue, orange/red for
  firm tissue, gray for unassigned surface areas).
- **T** — reset the torso, restore its support and physics state, and restart
  the punch cycle.
- **Close the window** — exit the test bed.

The glove still follows a scripted kinematic path (fixed straight by default,
with randomized attack profiles available). The balance response is a simple
support-release threshold and floor plane, not a full fighter skeleton,
articulated balance controller, or rigid-body character simulation. The
generated tetrahedra use one interior center point; this is a prototype for a
star-shaped, closed mesh, not a general tetrahedral mesher. There is no
self-collision, glove reaction, skeletal attachment, or grappling simulation
yet. The GLB importer supports a named surface plus region-volume meshes,
triangle primitives, and position/normal data. It reads `physics_role`,
`region_id`, and `material_id` from glTF node extras, with `Surface` and
`Region_*` node names as a fallback. The current abdomen and chest volumes are
sampled during initialization; the solver uses the material IDs to select
per-region compliance, while **M** displays the approximate surface coverage.

At startup the importer and testbed scene also report invalid role tags,
duplicate region IDs, open mesh topology, regions extending outside the surface,
unknown or missing material links, and regions receiving no tetrahedra.

## Architecture direction

The code separates portable engine-facing types and interfaces from the current
Windows implementations:

- `Core/Types` holds common values such as drawable extents.
- `Window` defines window handles and events, with SDL providing the current
  window-system implementation.
- `RenderEngine` defines CPU-side mesh, camera, transform, and renderer
  interfaces. `Adapters/Windows/D3D12` is the current graphics backend.
- `Assets/Gltf` contains the first GLB mesh loader.
- `Assets/Physics` loads reusable soft-body material definitions from the
  staged CSV material library.
- [`docs/BlenderPhysicsProperties.md`](docs/BlenderPhysicsProperties.md)
  documents the Blender custom-property schema for physics assets.
- [`docs/Genesis9BaseImport.md`](docs/Genesis9BaseImport.md) records the Genesis
  9 GLB inspection results, local testbed setup, and current importer limits.
- `Engine/EngineApplication` owns window and renderer startup, event dispatch,
  and the frame loop.
- `Engine/SoftBodyImpactScene` owns the testbed torso and glove meshes, imported
  material regions, soft-body instance, and deformation rendering.
- `Engine/TestBedCameraController` and `Engine/TestBedPunchController` contain
  testbed-only camera input and scripted impact behavior. They are private
  implementation components, not game-facing engine APIs.
- The top-level executable in `SoftBodyPhysicsEnginePrototype.cpp` is only a
  test host that calls the public DLL API.

`EngineApplication` still composes the testbed scene by default; the DLL does
not yet provide a general game scene or scene-registration API. This split
separates application-loop code from demo behavior without claiming the
game-facing API is finished.

These interfaces are an initial seam for future adapters, not a claim of
cross-platform support yet. Windows is the only implemented platform. Linux and
macOS will need their own window and rendering adapters, and the interfaces may
change as real use cases emerge.

## Build and run on Windows

Open the repository with Visual Studio 2022 as a CMake project, select the
`x64-debug` configure preset, then build and run `SoftPhysicsTestBed`. CMake
fetches SDL3 and cgltf during configuration. The build stages the regional torso
GLB under `assets/meshes` and the material library under `assets/physics` beside
the executable.

The Windows renderer uses Direct3D 12 from the Windows SDK. The current Windows
implementation is the only renderer adapter configured in this prototype.

## Next engineering steps

1. Add an alternative interior tetrahedralizer for high-poly or non-star-shaped
   surfaces while retaining `center_fan` as an explicit option for suitable
   low-poly assets.
2. Add a game-provided scene/application integration point so the DLL can host
   game content instead of always creating the testbed scene.
3. Add skeletal attachment constraints so gravity can act on body, hair, and
   clothing components with appropriate support.
4. Tune contact, impact, stiffness, damping, and mass parameters against
   repeatable impact cases.
5. Add self-collision and improve rigid support and balance behavior.
6. Profile the fixed-step solver, then expand toward a full fighter and arena.
7. As a late rendering optimization, measure and add reusable asset/resource
   caching, batching or GPU instancing where geometry is shared, and runtime
   texture/material atlas baking for character variants (UMA-style). Keep
   per-instance deformation data separate; this work may live in a dedicated
   character-assembly or rendering subsystem.

Prototype geometry is treated as meter-scale, with +Y up and +Z forward. The GLB
loader converts glTF's right-handed coordinates into that engine convention.

The early work should favor clear, inspectable experiments over premature
generalization. Physics APIs and renderer interfaces can expand as those
experiments reveal what the engine needs.
