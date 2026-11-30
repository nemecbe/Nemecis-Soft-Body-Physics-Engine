"""Pack Blender physics vertex groups into a glTF COLOR_1 attribute.

Run this script from Blender's Text Editor with the intended mesh active.
The source data remains in the mesh's vertex groups; this creates/updates a
vertex-color layer only as an export representation for Blender 2.81's glTF
exporter.

COLOR_1 channels:
    R = phys_softness_base (0 firm -> 1 compliant)
    G = phys_brace_response (0 no response -> 1 strong response)
    B = reserved (0)
    A = reserved (1)

The visible vertex tint stays in COLOR_0. The script intentionally refuses to
guess at layer ordering when an asset already has several vertex-color layers.
"""

import math

import bpy


SOFTNESS_GROUP = "phys_softness_base"
BRACE_GROUP = "phys_brace_response"
PHYSICS_LAYER = "PhysicsWeights"
BASE_LAYER = "BaseColor"


def _vertex_group_value(vertex, group_index):
    """Return a vertex's weight for one group, or None if it is unassigned."""
    for membership in vertex.groups:
        if membership.group == group_index:
            return membership.weight
    return None


def prepare_active_mesh():
    """Create/update the PhysicsWeights layer on the active mesh."""
    obj = bpy.context.active_object
    if obj is None or obj.type != "MESH":
        raise RuntimeError("Select a mesh object before running this exporter preparation script.")

    softness_group = obj.vertex_groups.get(SOFTNESS_GROUP)
    brace_group = obj.vertex_groups.get(BRACE_GROUP)
    if softness_group is None or brace_group is None:
        raise RuntimeError(
            "The active mesh needs both vertex groups: {} and {}.".format(
                SOFTNESS_GROUP, BRACE_GROUP))

    mesh = obj.data
    colors = mesh.vertex_colors

    # glTF COLOR_0 is left for appearance. If the asset has no color layer,
    # create a neutral first layer so the physics payload is unambiguously COLOR_1.
    if len(colors) == 0:
        base = colors.new(name=BASE_LAYER)
        for loop_color in base.data:
            loop_color.color = (1.0, 1.0, 1.0, 1.0)

    existing_physics_index = next(
        (index for index, layer in enumerate(colors) if layer.name == PHYSICS_LAYER),
        None)

    if len(colors) == 1:
        if existing_physics_index == 0:
            raise RuntimeError(
                "PhysicsWeights is currently COLOR_0. Rename or add a visual COLOR_0 layer "
                "first so physics remains separate from render tint.")
        physics_layer = colors.new(name=PHYSICS_LAYER)
        physics_index = len(colors) - 1
    elif existing_physics_index is not None:
        physics_layer = colors[existing_physics_index]
        physics_index = existing_physics_index
    else:
        raise RuntimeError(
            "The mesh already has multiple vertex-color layers but no PhysicsWeights layer. "
            "Create/reorder a PhysicsWeights layer into position 2 (COLOR_1) before retrying.")

    if physics_index != 1:
        raise RuntimeError(
            "PhysicsWeights must be the second vertex-color layer (glTF COLOR_1); "
            "current index is {}. Reorder the vertex-color layers so the visible layer "
            "is first and PhysicsWeights is second.".format(physics_index))

    # Validate all vertex values before writing any loop colors.
    vertex_values = []
    for vertex in mesh.vertices:
        softness = _vertex_group_value(vertex, softness_group.index)
        brace = _vertex_group_value(vertex, brace_group.index)
        if softness is None or brace is None:
            raise RuntimeError(
                "Physics groups must assign every mesh vertex; vertex {} is missing a value.".format(
                    vertex.index))
        if (not math.isfinite(softness) or not math.isfinite(brace) or
                softness < 0.0 or softness > 1.0 or brace < 0.0 or brace > 1.0):
            raise RuntimeError(
                "Physics weights must be finite values in [0, 1]; invalid value at vertex {}.".format(
                    vertex.index))
        vertex_values.append((softness, brace))

    for loop_index, loop in enumerate(mesh.loops):
        softness, brace = vertex_values[loop.vertex_index]
        physics_layer.data[loop_index].color = (softness, brace, 0.0, 1.0)

    obj["physics_vertex_attribute"] = "COLOR_1: R=phys_softness_base, G=phys_brace_response"
    print("Prepared {} on {}: {} loops; glTF COLOR_1 R=softness, G=brace response.".format(
        PHYSICS_LAYER, obj.name, len(mesh.loops)))
    print("The vertex groups remain the editable source. Save the .blend, then export with Vertex Colors enabled.")


prepare_active_mesh()
