# Genesis 9 Base GLB Testbed Import

## Asset inspection

`Genesis 9 Base.glb` is a valid binary glTF 2.0 file (about 970 MB). Its main body node is `Genesis9.Shape`; that mesh has seven material primitives, 27,087 exported render-vertex entries, 50,312 triangles, skinning attributes, and 891 morph targets. The file also contains separate eyelashes, tear, eye, mouth, and eyebrow-card meshes.

The current export does **not** contain the engine's physics metadata or painted maps:

- No node has a `physics_role`, `region_id`, or `material_id` extra.
- No primitive has `COLOR_1`, so the softness and brace-response maps were not included in this export.
- No region-volume meshes are present.
- It has a 315-joint skin and 891 morph targets, but no animation clips.

The importer therefore uses the mesh-local base positions of `Genesis9.Shape`, ignores its rig-root transform, auxiliary meshes, skeleton, and morph targets, and uses the solver's body-level fallback settings. The rig root in this export applies a 0.01 scale and a 90-degree rotation even though the mesh-local body is already roughly 1.7 meters tall and Y-up; applying those parent transforms without skinning made the figure tiny and horizontal. The testbed now frames its camera from the imported mesh bounds. Material images are also not rendered by the current renderer. The large morph data remains inside the GLB and is currently read into memory during buffer loading even though the engine does not apply it.

The resulting full-body mesh is a useful import, rendering, collision, and performance stress asset. The current center-fan soft-body solver was designed for a compact, closed, approximately star-shaped prototype mesh. Applying it to a full articulated figure can create poor interior tetrahedra and is not a calibrated anatomical simulation. The testbed therefore skips soft-body initialization for skinned surfaces, keeps the figure visible in its undeformed pose, and logs that physics is disabled. Per-region response also remains unavailable until a later Blender export includes the region data and `COLOR_1` map.

## Select the asset for the Windows testbed

The CMake cache variable `SOFTPHYSICS_TESTBED_MESH_ASSET` selects which GLB is staged next to the testbed executable. The default remains the small `RegionalTorsoTest.glb` in the repository. To use this export, set the variable to:

```text
G:/Applications/Development/GPT Projects/Soft Physics Game Engine/Blender Projects/Gen 9/Genesis 9 Base.glb
```

Then reconfigure and build. CMake copies the selected file into the build output's `assets/meshes` folder under its original filename. The source GLB stays outside the repository.

This workspace has a local `x64-debug-genesis9` configure preset in the ignored `CMakeUserPresets.json`, so select **x64 Debug - Genesis 9 Base** in Visual Studio and reconfigure. It sets `SOFTPHYSICS_TESTBED_MESH_ASSET` to the full path above without adding the machine-specific path to the shared `CMakePresets.json`.

When the export includes the physics authoring data, retain the same CMake setting and regenerate the GLB. The loader will then read `COLOR_1` and the node extras alongside the base mesh.
