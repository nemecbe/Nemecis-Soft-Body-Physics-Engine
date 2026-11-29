# Blender Physics Properties

This document defines the Blender custom properties used to label physics mesh
objects before exporting them to GLB. Property names and values are case
sensitive. Export custom properties as glTF extras so the engine can read them.

## Current GLB object schema

The current importer expects one visible surface mesh and zero or more interior
region-volume meshes in the same GLB. Each physics mesh object should have a
string `physics_role` property. A few legacy name-based fallbacks remain for
older exports; the testbed reports when it uses one of them.

| Blender object kind | Property | Type | Required value or rule |
| --- | --- | --- | --- |
| Surface mesh | `physics_role` | String | `surface`; exactly one surface per soft-body GLB |
| Surface mesh | `tetrahedralization_method` | String | Optional algorithm override; `center_fan` is the only supported value currently |
| Region volume mesh | `physics_role` | String | `region_volume` |
| Region volume mesh | `region_id` | String | Unique ID within the soft-body asset, such as `abdomen` or `chest` |
| Region volume mesh | `material_id` | String | ID present in `assets/physics/materials.csv`, such as `soft_tissue` or `firm_tissue` |

The surface mesh does not need `region_id` or `material_id`. Camera and light
nodes are ignored by the importer.

If `tetrahedralization_method` is omitted, the current engine defaults to
`center_fan` to preserve existing assets. Keep this explicit override for
low-poly, approximately star-shaped surfaces where center-fan generation works
well. Other methods can be selected after they are implemented; requesting an
unsupported value currently stops initialization with a clear error.

## Geometry and export requirements

- Keep the surface and its region volumes in the same GLB and coordinate space.
- The surface must be a closed triangle mesh with position and normal data.
- Each region volume should be a closed triangle mesh contained inside the
  surface. Region volumes define material areas; they are not rendered.
- Avoid overlapping region volumes for now. If they overlap, the first matching
  region in the GLB determines a tetrahedron's material.
- In Blender's glTF export options, enable **Custom Properties** or **Export
  custom properties as glTF extras**.
- Give objects readable names such as `Surface` and `Region_Abdomen`. The
  importer can use these names as a fallback, but custom property values are
  authoritative.

At load time, the importer checks that there is exactly one surface, rejects
unsupported explicit physics roles and duplicate region IDs, and warns about
missing IDs or material IDs. It also checks whether mesh edges form a closed
two-manifold after welding duplicate positions (common at normal/UV seams).
Region containment is sampled using region vertices and triangle face centers;
this is a practical placement check, not a proof that every point lies inside.

## Material definitions

`material_id` links a region to a reusable definition in
`assets/physics/materials.csv`. That file currently holds stretch compliance,
volume compliance, and debug color. To add or tune a material, add or edit a row
there and use its exact ID on the Blender region object. Build the project to
stage the updated CSV beside the test executable; no C++ change is required for
new material IDs.

The current starter asset uses:

- `Region_Abdomen`: `region_id = abdomen`, `material_id = soft_tissue`
- `Region_Chest`: `region_id = chest`, `material_id = firm_tissue`
- `Surface`: optional `tetrahedralization_method = center_fan`

## Body-level settings not imported from Blender yet

The engine currently gets total mass, damping, contact response, support
settings, solver iterations, and the per-object gravity scale from
`SoftBodyConfig` in C++. World gravity comes from `EngineConfig`. These values
are not Blender custom properties yet, so do not add them to Blender expecting
the current importer to use them.

When body-level asset settings are added, the intended fields are:

| Property | Type | Meaning |
| --- | --- | --- |
| `total_mass_kg` | Number | Total soft-body mass |
| `gravity_scale` | Number | Multiplier for world gravity; `0` disables gravity for that object |
| `damping` | Number | How quickly motion settles |

These planned fields should live on a body root/physics object and be imported
only after the engine supports that object-level schema. World gravity itself
remains a scene or engine setting.

## Validation checklist

Before using an exported asset, confirm:

1. Exactly one mesh node has `physics_role = surface`.
2. Every region mesh has `physics_role = region_volume`, a unique `region_id`,
   and a `material_id` present in the material library.
3. The GLB contains the custom properties as node extras.
4. The testbed console reports the expected region/material pairs and nonzero
   tetrahedron coverage for each region. Zero coverage means the region did not
   match any generated simulation tetrahedra.
5. Resolve any topology, containment, missing-property, or unknown-material
   warnings before relying on the asset. Unknown material IDs currently use
   fallback physics settings, so the body still starts but does not use the
   intended material values.
6. Press **M** in the testbed and confirm the displayed region colors match the
   Blender layout.
