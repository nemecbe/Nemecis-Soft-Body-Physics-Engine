# Blender Physics Weight Export

This pipeline keeps the editable authoring data in Blender vertex groups and writes a glTF vertex-color attribute as a transport format. The visible material color remains independent from the simulation values.

## Attribute convention

The surface mesh uses the second Blender vertex-color layer, exported as glTF `COLOR_1`:

| Channel | Blender source vertex group | Meaning |
| --- | --- | --- |
| R | `phys_softness_base` | Baseline relative compliance: `0` is firm and `1` is soft |
| G | `phys_brace_response` | How strongly activation can stiffen this point: `0` is unaffected and `1` responds fully |
| B | Reserved | `0` |
| A | Reserved | `1` |

Keep the visible color layer first (`COLOR_0`). If the asset has no visible vertex-color layer, the preparation script creates a neutral white one so the physics layer can remain `COLOR_1`. Do not put simulation fields into `COLOR_0`; the renderer uses it for appearance.

These are normalized authoring weights, not measured Young's modulus or stiffness in physical units. The runtime will combine them with material configuration and actor state (such as bracing) to derive solver parameters.

## Blender 2.81 workflow

1. Work in a copy of the `.blend` file and select the surface mesh object (for Genesis, the mesh named `Surface`).
2. In Object Data Properties > Vertex Groups, create `phys_softness_base` and `phys_brace_response` if absent. Paint both groups across every vertex. Unassigned vertices are treated as an error so missing data cannot silently become a physical default.
3. Open the Blender Text Editor, load `tools/blender/prepare_physics_weights_for_gltf.py`, and click **Run Script** with the surface mesh active. The script validates the groups and prepares/updates a vertex-color layer called `PhysicsWeights` as the second layer.
4. Save the `.blend` file. The vertex groups are the editable source of truth; `PhysicsWeights` is a generated export copy and can be regenerated after painting changes.
5. Export the selected asset as glTF Binary (`.glb`). In the glTF exporter options, enable **Data > Mesh > Vertex Colors**. Export the surface and any intended region meshes together, preserving their extras/custom properties.
6. Load the GLB through `load_glb_soft_body_asset`. The importer reads `COLOR_1` into `surfacePhysicsWeights`; `COLOR_0` continues to populate visible vertex colors. If no `COLOR_1` is present, that vector remains empty for legacy compatibility.

The exporter writes each source vertex's weights to every polygon corner (loop) that references it. This is necessary because glTF vertex attributes are attached to exported vertices, and exporters may split a Blender vertex at UV, normal, or material seams. Consequently, imported physics weights initially align with render vertices. A later physics-mesh build step should merge equivalent seam duplicates or transfer/interpolate the values onto simulation nodes and tetrahedra.

## Cautions

- Keep the physics layer second. Blender 2.81's glTF exporter maps vertex-color layers by order to `COLOR_0`, `COLOR_1`, and so on.
- The preparation script intentionally stops if multiple color layers make the intended ordering ambiguous. Resolve the order explicitly rather than guessing.
- Re-run the preparation script whenever either source vertex group changes.
- Inspect the resulting `COLOR_1` values in the imported asset or a glTF inspector before trusting them in the solver. This first pass only transfers and reads the maps; it does not yet apply them to soft-body simulation.
- Treat the current painted values as a tunable qualitative starting map, not anatomically calibrated measurements.
