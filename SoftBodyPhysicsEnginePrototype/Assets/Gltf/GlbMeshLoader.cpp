#define CGLTF_IMPLEMENTATION
#include <cgltf.h>

#include "GlbMeshLoader.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace
{
    using softphysics::renderengine::Vector3;
    using softphysics::assets::SurfacePhysicsWeights;

    float dot(Vector3 a, Vector3 b)
    {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }

    std::uint64_t edge_key(std::uint32_t a, std::uint32_t b)
    {
        if (a > b) std::swap(a, b);
        return (static_cast<std::uint64_t>(a) << 32) | b;
    }

    bool normalize(Vector3& value)
    {
        const float lengthSquared = value.x * value.x + value.y * value.y + value.z * value.z;
        if (!std::isfinite(lengthSquared) || lengthSquared < 1.0e-12f)
        {
            return false;
        }
        const float inverseLength = 1.0f / std::sqrt(lengthSquared);
        value.x *= inverseLength;
        value.y *= inverseLength;
        value.z *= inverseLength;
        return true;
    }

    bool read_vec3(const cgltf_accessor* accessor, cgltf_size index, Vector3& value)
    {
        float components[3]{};
        if (accessor == nullptr || accessor->type != cgltf_type_vec3 ||
            !cgltf_accessor_read_float(accessor, index, components, 3))
        {
            return false;
        }
        value = {components[0], components[1], components[2]};
        return true;
    }

    std::string read_extra_string(const cgltf_data& data, const cgltf_extras& extras,
                                  std::string_view key)
    {
        if (data.json == nullptr || extras.end_offset <= extras.start_offset ||
            extras.end_offset > data.json_size)
        {
            return {};
        }
        const std::string_view json(data.json + extras.start_offset,
                                    extras.end_offset - extras.start_offset);
        const std::string needle = "\"" + std::string(key) + "\"";
        const auto keyPosition = json.find(needle);
        if (keyPosition == std::string_view::npos)
        {
            return {};
        }
        const auto colon = json.find(':', keyPosition + needle.size());
        if (colon == std::string_view::npos)
        {
            return {};
        }
        const auto quote = json.find('"', colon + 1);
        if (quote == std::string_view::npos)
        {
            return {};
        }
        const auto endQuote = json.find('"', quote + 1);
        return endQuote == std::string_view::npos
            ? std::string{}
            : std::string(json.substr(quote + 1, endQuote - quote - 1));
    }

    softphysics::renderengine::MeshData load_node_mesh(
        const cgltf_data& data, const cgltf_node& node, std::string& errorMessage,
        std::vector<SurfacePhysicsWeights>* physicsWeights = nullptr)
    {
        using softphysics::renderengine::MeshData;
        MeshData mesh;
        float world[16]{};
        if (node.skin == nullptr)
        {
            cgltf_node_transform_world(&node, world);
        }
        else
        {
            // Skinning is not implemented yet. Use the skinned mesh's own base
            // coordinates instead of applying its rig-root transform, which can
            // encode the armature's axis conversion and centimeter scale.
            world[0] = world[5] = world[10] = world[15] = 1.0f;
        }
        const float a = world[0], b = world[4], c = world[8];
        const float d = world[1], e = world[5], f = world[9];
        const float g = world[2], h = world[6], i = world[10];
        const float determinant = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
        if (!std::isfinite(determinant) || std::abs(determinant) < 1.0e-12f)
        {
            errorMessage = "A mesh node has a singular or invalid world transform.";
            return {};
        }

        bool checkedPhysicsAttributeLayout = false;
        bool primitiveLayoutHasPhysicsAttribute = false;
        for (cgltf_size primitiveIndex = 0; primitiveIndex < node.mesh->primitives_count; ++primitiveIndex)
        {
            const auto& primitive = node.mesh->primitives[primitiveIndex];
            if (primitive.type != cgltf_primitive_type_triangles)
            {
                errorMessage = "The GLB importer supports triangle-list primitives only.";
                return {};
            }
            const auto* positions = cgltf_find_accessor(&primitive, cgltf_attribute_type_position, 0);
            const auto* normals = cgltf_find_accessor(&primitive, cgltf_attribute_type_normal, 0);
            const auto* colors = cgltf_find_accessor(&primitive, cgltf_attribute_type_color, 0);
            // COLOR_1 is our asset convention for physics weights. COLOR_0 stays available
            // for the usual visible vertex tint and is never repurposed for simulation data.
            const auto* physicsColors = cgltf_find_accessor(&primitive, cgltf_attribute_type_color, 1);
            if (positions == nullptr || normals == nullptr || positions->count != normals->count ||
                positions->count < 3 || positions->count >
                    std::numeric_limits<std::uint32_t>::max() - mesh.vertices.size())
            {
                errorMessage = "Each mesh primitive needs matching position and normal attributes.";
                return {};
            }
            if (colors != nullptr && (colors->count != positions->count ||
                (colors->type != cgltf_type_vec3 && colors->type != cgltf_type_vec4)))
            {
                errorMessage = "The mesh color attribute has an unsupported layout.";
                return {};
            }
            if (physicsColors != nullptr && (physicsColors->count != positions->count ||
                (physicsColors->type != cgltf_type_vec3 && physicsColors->type != cgltf_type_vec4)))
            {
                errorMessage = "The COLOR_1 physics attribute has an unsupported layout.";
                return {};
            }
            if (physicsWeights != nullptr)
            {
                const bool thisPrimitiveHasPhysics = physicsColors != nullptr;
                if (checkedPhysicsAttributeLayout &&
                    thisPrimitiveHasPhysics != primitiveLayoutHasPhysicsAttribute)
                {
                    errorMessage = "Every surface primitive must either provide COLOR_1 physics data or omit it.";
                    return {};
                }
                checkedPhysicsAttributeLayout = true;
                primitiveLayoutHasPhysicsAttribute = thisPrimitiveHasPhysics;
            }
            const auto baseVertex = static_cast<std::uint32_t>(mesh.vertices.size());
            const float baseColor[4] = {
                primitive.material ? primitive.material->pbr_metallic_roughness.base_color_factor[0] : 1.0f,
                primitive.material ? primitive.material->pbr_metallic_roughness.base_color_factor[1] : 1.0f,
                primitive.material ? primitive.material->pbr_metallic_roughness.base_color_factor[2] : 1.0f,
                primitive.material ? primitive.material->pbr_metallic_roughness.base_color_factor[3] : 1.0f};

            for (cgltf_size vertexIndex = 0; vertexIndex < positions->count; ++vertexIndex)
            {
                Vector3 position{}, normal{};
                if (!read_vec3(positions, vertexIndex, position) || !read_vec3(normals, vertexIndex, normal))
                {
                    errorMessage = "Could not read a position or normal from the mesh.";
                    return {};
                }
                // Bake the complete node hierarchy transform into model-space vertices.
                const Vector3 transformedPosition{
                    a * position.x + b * position.y + c * position.z + world[12],
                    d * position.x + e * position.y + f * position.z + world[13],
                    g * position.x + h * position.y + i * position.z + world[14]};
                if (!std::isfinite(transformedPosition.x) ||
                    !std::isfinite(transformedPosition.y) ||
                    !std::isfinite(transformedPosition.z))
                {
                    errorMessage = "The mesh contains a non-finite transformed vertex position.";
                    return {};
                }
                // Normals use inverse-transpose so non-uniform and mirrored scales remain correct.
                normal = {
                    ((e * i - f * h) * normal.x + (f * g - d * i) * normal.y + (d * h - e * g) * normal.z) / determinant,
                    ((c * h - b * i) * normal.x + (a * i - c * g) * normal.y + (b * g - a * h) * normal.z) / determinant,
                    ((b * f - c * e) * normal.x + (c * d - a * f) * normal.y + (a * e - b * d) * normal.z) / determinant};
                if (!normalize(normal))
                {
                    errorMessage = "The mesh contains an invalid normal.";
                    return {};
                }
                float color[4] = {1, 1, 1, 1};
                if (colors != nullptr)
                {
                    const cgltf_size count = cgltf_num_components(colors->type);
                    if (!cgltf_accessor_read_float(colors, vertexIndex, color, count))
                    {
                        errorMessage = "Could not read a vertex color from the mesh.";
                        return {};
                    }
                    if (count == 3) color[3] = 1.0f;
                }
                if (physicsWeights != nullptr && physicsColors != nullptr)
                {
                    float physics[4] = {0.48f, 0.0f, 0.0f, 1.0f};
                    const cgltf_size count = cgltf_num_components(physicsColors->type);
                    if (!cgltf_accessor_read_float(physicsColors, vertexIndex, physics, count))
                    {
                        errorMessage = "Could not read the COLOR_1 physics attribute.";
                        return {};
                    }
                    if (!std::isfinite(physics[0]) || !std::isfinite(physics[1]) ||
                        physics[0] < 0.0f || physics[0] > 1.0f ||
                        physics[1] < 0.0f || physics[1] > 1.0f)
                    {
                        errorMessage = "The COLOR_1 softness and brace values must be finite and in [0, 1].";
                        return {};
                    }
                    physicsWeights->push_back({physics[0], physics[1]});
                }
                // Reflect glTF's right-handed Z axis into the engine's +Z-forward coordinates.
                mesh.vertices.push_back({
                    {transformedPosition.x, transformedPosition.y, -transformedPosition.z},
                    {normal.x, normal.y, -normal.z},
                    {color[0] * baseColor[0], color[1] * baseColor[1],
                     color[2] * baseColor[2], color[3] * baseColor[3]}});
            }

            const cgltf_size indexCount = primitive.indices ? primitive.indices->count : positions->count;
            if (indexCount % 3 != 0 || indexCount >
                std::numeric_limits<std::uint32_t>::max() - mesh.indices.size())
            {
                errorMessage = "The mesh index data does not contain complete triangles.";
                return {};
            }
            const cgltf_size firstIndex = mesh.indices.size();
            for (cgltf_size index = 0; index < indexCount; ++index)
            {
                const cgltf_size local = primitive.indices ? cgltf_accessor_read_index(primitive.indices, index) : index;
                if (local >= positions->count)
                {
                    errorMessage = "The mesh contains an index outside its vertex range.";
                    return {};
                }
                mesh.indices.push_back(baseVertex + static_cast<std::uint32_t>(local));
            }
            // Z reflection reverses orientation; a negative world determinant reverses it again.
            if (determinant > 0.0f)
            {
                for (cgltf_size index = firstIndex; index < mesh.indices.size(); index += 3)
                    std::swap(mesh.indices[index + 1], mesh.indices[index + 2]);
            }
        }
        return mesh;
    }

    std::string lowercase(std::string value)
    {
        std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c)
        {
            return static_cast<char>(std::tolower(c));
        });
        return value;
    }

    Vector3 mesh_position(const softphysics::renderengine::MeshData& mesh, std::uint32_t index)
    {
        const auto& position = mesh.vertices[index].position;
        return {position[0], position[1], position[2]};
    }

    bool validate_closed_triangle_mesh(
        const softphysics::renderengine::MeshData& mesh,
        std::string& problem)
    {
        if (mesh.indices.size() < 12 || mesh.indices.size() % 3 != 0)
        {
            problem = "the mesh has too few indices or incomplete triangles";
            return false;
        }

        // Weld position duplicates before counting edges. GLB exporters split
        // vertices at normal or UV seams even when the physical surface is closed.
        constexpr float weldDistance = 1.0e-5f;
        constexpr float weldDistanceSquared = weldDistance * weldDistance;
        struct Cell
        {
            std::int64_t x, y, z;
            bool operator==(const Cell&) const = default;
        };
        struct CellHash
        {
            std::size_t operator()(const Cell& cell) const noexcept
            {
                auto hash = std::hash<std::int64_t>{}(cell.x);
                hash ^= std::hash<std::int64_t>{}(cell.y) + 0x9e3779b9u + (hash << 6) + (hash >> 2);
                hash ^= std::hash<std::int64_t>{}(cell.z) + 0x9e3779b9u + (hash << 6) + (hash >> 2);
                return hash;
            }
        };
        const auto cell_for = [=](Vector3 point)
        {
            return Cell{
                static_cast<std::int64_t>(std::floor(point.x / weldDistance)),
                static_cast<std::int64_t>(std::floor(point.y / weldDistance)),
                static_cast<std::int64_t>(std::floor(point.z / weldDistance))};
        };
        std::vector<Vector3> weldedPositions;
        std::vector<std::uint32_t> weldedIndices(mesh.vertices.size());
        std::unordered_map<Cell, std::vector<std::uint32_t>, CellHash> cells;
        weldedPositions.reserve(mesh.vertices.size());
        cells.reserve(mesh.vertices.size());
        for (std::size_t index = 0; index < mesh.vertices.size(); ++index)
        {
            const Vector3 position = mesh_position(mesh, static_cast<std::uint32_t>(index));
            const Cell cell = cell_for(position);
            std::uint32_t weldedIndex = std::numeric_limits<std::uint32_t>::max();
            for (std::int64_t x = -1; x <= 1 && weldedIndex == std::numeric_limits<std::uint32_t>::max(); ++x)
            {
                for (std::int64_t y = -1; y <= 1 && weldedIndex == std::numeric_limits<std::uint32_t>::max(); ++y)
                {
                    for (std::int64_t z = -1; z <= 1 && weldedIndex == std::numeric_limits<std::uint32_t>::max(); ++z)
                    {
                        const auto found = cells.find({cell.x + x, cell.y + y, cell.z + z});
                        if (found == cells.end()) continue;
                        for (const auto candidate : found->second)
                        {
                            const Vector3 delta{
                                position.x - weldedPositions[candidate].x,
                                position.y - weldedPositions[candidate].y,
                                position.z - weldedPositions[candidate].z};
                            if (dot(delta, delta) <= weldDistanceSquared)
                            {
                                weldedIndex = candidate;
                                break;
                            }
                        }
                    }
                }
            }
            if (weldedIndex == std::numeric_limits<std::uint32_t>::max())
            {
                weldedIndex = static_cast<std::uint32_t>(weldedPositions.size());
                weldedPositions.push_back(position);
                cells[cell].push_back(weldedIndex);
            }
            weldedIndices[index] = weldedIndex;
        }

        // A closed two-manifold triangle mesh uses each undirected edge twice.
        std::unordered_map<std::uint64_t, std::uint32_t> edgeUseCounts;
        edgeUseCounts.reserve(mesh.indices.size());
        for (std::size_t index = 0; index < mesh.indices.size(); index += 3)
        {
            const auto a = mesh.indices[index];
            const auto b = mesh.indices[index + 1];
            const auto c = mesh.indices[index + 2];
            if (a >= weldedIndices.size() || b >= weldedIndices.size() ||
                c >= weldedIndices.size())
            {
                problem = "the mesh has an index outside its vertex range";
                return false;
            }
            const auto wa = weldedIndices[a];
            const auto wb = weldedIndices[b];
            const auto wc = weldedIndices[c];
            if (wa == wb || wb == wc || wc == wa)
            {
                problem = "the mesh has a degenerate triangle after welding";
                return false;
            }
            ++edgeUseCounts[edge_key(wa, wb)];
            ++edgeUseCounts[edge_key(wb, wc)];
            ++edgeUseCounts[edge_key(wc, wa)];
        }
        for (const auto& [edge, count] : edgeUseCounts)
        {
            static_cast<void>(edge);
            if (count != 2)
            {
                problem = "the mesh is open or non-manifold (an edge is not used exactly twice)";
                return false;
            }
        }
        return true;
    }

    bool point_inside_mesh(Vector3 point, const softphysics::renderengine::MeshData& mesh)
    {
        // Odd/even ray crossings give a lightweight containment check for closed meshes.
        const Vector3 rayDirection{1.0f, 0.37139067f, 0.5291732f};
        std::size_t intersections = 0;
        constexpr float epsilon = 1.0e-7f;
        for (std::size_t index = 0; index + 2 < mesh.indices.size(); index += 3)
        {
            const Vector3 a = mesh_position(mesh, mesh.indices[index]);
            const Vector3 b = mesh_position(mesh, mesh.indices[index + 1]);
            const Vector3 c = mesh_position(mesh, mesh.indices[index + 2]);
            const Vector3 edge1{b.x - a.x, b.y - a.y, b.z - a.z};
            const Vector3 edge2{c.x - a.x, c.y - a.y, c.z - a.z};
            const Vector3 p{
                rayDirection.y * edge2.z - rayDirection.z * edge2.y,
                rayDirection.z * edge2.x - rayDirection.x * edge2.z,
                rayDirection.x * edge2.y - rayDirection.y * edge2.x};
            const float determinant = dot(edge1, p);
            if (std::abs(determinant) < epsilon)
            {
                continue;
            }
            const float inverseDeterminant = 1.0f / determinant;
            const Vector3 fromA{point.x - a.x, point.y - a.y, point.z - a.z};
            const float u = dot(fromA, p) * inverseDeterminant;
            if (u < -epsilon || u > 1.0f + epsilon)
            {
                continue;
            }
            const Vector3 q{
                fromA.y * edge1.z - fromA.z * edge1.y,
                fromA.z * edge1.x - fromA.x * edge1.z,
                fromA.x * edge1.y - fromA.y * edge1.x};
            const float v = dot(rayDirection, q) * inverseDeterminant;
            if (v < -epsilon || u + v > 1.0f + epsilon)
            {
                continue;
            }
            if (dot(edge2, q) * inverseDeterminant > epsilon)
            {
                ++intersections;
            }
        }
        return (intersections % 2) == 1;
    }

    bool region_is_inside_surface(
        const softphysics::renderengine::MeshData& region,
        const softphysics::renderengine::MeshData& surface)
    {
        // Check each region vertex and face center to catch misplaced helper volumes.
        for (std::size_t index = 0; index < region.vertices.size(); ++index)
        {
            if (!point_inside_mesh(mesh_position(region, static_cast<std::uint32_t>(index)), surface))
            {
                return false;
            }
        }
        for (std::size_t index = 0; index + 2 < region.indices.size(); index += 3)
        {
            const Vector3 a = mesh_position(region, region.indices[index]);
            const Vector3 b = mesh_position(region, region.indices[index + 1]);
            const Vector3 c = mesh_position(region, region.indices[index + 2]);
            const Vector3 center{
                (a.x + b.x + c.x) / 3.0f,
                (a.y + b.y + c.y) / 3.0f,
                (a.z + b.z + c.z) / 3.0f};
            if (!point_inside_mesh(center, surface))
            {
                return false;
            }
        }
        return true;
    }
}

namespace softphysics::assets
{
    std::optional<SoftBodyGlbAsset> load_glb_soft_body_asset(
        const std::filesystem::path& path, std::string& errorMessage)
    {
        cgltf_options options{};
        cgltf_data* parsed = nullptr;
        const std::string pathString = path.string();
        const auto parse = cgltf_parse_file(&options, pathString.c_str(), &parsed);
        if (parse != cgltf_result_success)
        {
            if (parsed) cgltf_free(parsed);
            errorMessage = "cgltf could not parse the file (result " + std::to_string(static_cast<int>(parse)) + ").";
            return std::nullopt;
        }
        const std::unique_ptr<cgltf_data, decltype(&cgltf_free)> data(parsed, &cgltf_free);
        const auto buffers = cgltf_load_buffers(&options, parsed, pathString.c_str());
        if (buffers != cgltf_result_success)
        {
            errorMessage = "cgltf could not load the mesh buffer (result " + std::to_string(static_cast<int>(buffers)) + ").";
            return std::nullopt;
        }
        const auto validation = cgltf_validate(parsed);
        if (validation != cgltf_result_success)
        {
            errorMessage = "The glTF asset failed validation (result " + std::to_string(static_cast<int>(validation)) + ").";
            return std::nullopt;
        }

        SoftBodyGlbAsset asset;
        bool hasSurface = false;
        std::unordered_set<std::string> regionIds;
        for (cgltf_size nodeIndex = 0; nodeIndex < parsed->nodes_count; ++nodeIndex)
        {
            const auto& node = parsed->nodes[nodeIndex];
            if (node.mesh == nullptr) continue; // Cameras and lights are intentionally ignored.
            std::string role = read_extra_string(*parsed, node.extras, "physics_role");
            std::string regionId = read_extra_string(*parsed, node.extras, "region_id");
            std::string materialId = read_extra_string(*parsed, node.extras, "material_id");
            std::string tetrahedralizationMethod = read_extra_string(
                *parsed, node.extras, "tetrahedralization_method");
            if (role.empty())
            {
                // Name-based fallback supports the first Blender export, which omitted extras.
                const std::string name = node.name ? node.name : "";
                if (name == "Surface")
                {
                    role = "surface";
                    asset.validationWarnings.push_back(
                        "Node 'Surface' has no physics_role; its role was inferred from its name.");
                }
                else if (name == "Genesis9.Shape")
                {
                    // The DAZ Genesis export has no engine-specific role extras. Its
                    // principal skinned body mesh is still a usable static base surface.
                    role = "surface";
                    asset.validationWarnings.push_back(
                        "Node 'Genesis9.Shape' has no physics_role; it was selected as the surface by name.");
                }
                else if (name.rfind("Region_", 0) == 0)
                {
                    role = "region_volume";
                    if (regionId.empty()) regionId = lowercase(name.substr(7));
                    asset.validationWarnings.push_back(
                        "Node '" + name + "' has no physics_role; its region role was inferred from its name.");
                }
                else if (parsed->nodes_count == 1)
                {
                    role = "surface"; // legacy one-node assets
                    asset.validationWarnings.push_back(
                        "The single untagged mesh node was treated as the surface for legacy compatibility.");
                }
                else
                {
                    asset.validationWarnings.push_back(
                        "Mesh node '" + std::string(node.name ? node.name : "(unnamed)") +
                        "' has no recognized physics_role and was ignored.");
                    continue;
                }
            }
            else if (role != "surface" && role != "region_volume")
            {
                errorMessage = "Mesh node '" + std::string(node.name ? node.name : "(unnamed)") +
                    "' has unsupported physics_role '" + role +
                    "'. Expected 'surface' or 'region_volume'.";
                return std::nullopt;
            }

            std::string meshError;
            auto mesh = load_node_mesh(
                *parsed, node, meshError,
                role == "surface" ? &asset.surfacePhysicsWeights : nullptr);
            if (!meshError.empty())
            {
                errorMessage = (node.name ? std::string(node.name) + ": " : std::string{}) + meshError;
                return std::nullopt;
            }
            if (mesh.vertices.empty() || mesh.indices.empty())
            {
                errorMessage = "Mesh node '" + std::string(node.name ? node.name : "(unnamed)") + "' has no triangle geometry.";
                return std::nullopt;
            }
            std::string topologyProblem;
            if (!validate_closed_triangle_mesh(mesh, topologyProblem))
            {
                asset.validationWarnings.push_back(
                    "Mesh node '" + std::string(node.name ? node.name : "(unnamed)") +
                    "' is not a closed manifold triangle mesh: " + topologyProblem + ".");
            }
            if (role == "surface")
            {
                if (hasSurface)
                {
                    errorMessage = "The GLB contains more than one surface mesh.";
                    return std::nullopt;
                }
                asset.surfaceMesh = std::move(mesh);
                if (node.skin != nullptr)
                {
                    asset.surfaceHasSkinning = true;
                    asset.validationWarnings.push_back(
                        "Surface node '" + std::string(node.name ? node.name : "(unnamed)") +
                        "' has skinning data; the loader uses mesh-local base positions without applying the skeleton or its parent transforms.");
                }
                cgltf_size morphTargetCount = 0;
                for (cgltf_size primitiveIndex = 0; primitiveIndex < node.mesh->primitives_count; ++primitiveIndex)
                {
                    morphTargetCount = std::max(
                        morphTargetCount, node.mesh->primitives[primitiveIndex].targets_count);
                }
                if (morphTargetCount > 0)
                {
                    asset.validationWarnings.push_back(
                        "Surface mesh contains " + std::to_string(morphTargetCount) +
                        " morph targets; the loader currently imports only the base shape.");
                }
                if (!tetrahedralizationMethod.empty())
                {
                    asset.tetrahedralizationMethod = std::move(tetrahedralizationMethod);
                }
                hasSurface = true;
            }
            else if (role == "region_volume")
            {
                if (regionId.empty())
                {
                    regionId = node.name ? node.name : "unnamed_region";
                    asset.validationWarnings.push_back(
                        "Region node '" + regionId + "' has no region_id; its node name was used.");
                }
                if (!regionIds.insert(regionId).second)
                {
                    errorMessage = "The GLB contains duplicate region_id '" + regionId + "'.";
                    return std::nullopt;
                }
                if (materialId.empty())
                {
                    asset.validationWarnings.push_back(
                        "Region '" + regionId + "' has no material_id; fallback material settings will be used.");
                }
                asset.regions.push_back({std::move(regionId), std::move(materialId), std::move(mesh)});
            }
        }
        if (!hasSurface)
        {
            errorMessage = "The GLB has no surface mesh. Tag one node physics_role='surface' or name it Surface.";
            return std::nullopt;
        }
        if (asset.surfacePhysicsWeights.empty())
        {
            asset.validationWarnings.push_back(
                "The surface has no COLOR_1 physics map; per-vertex softness and brace response are unavailable.");
        }
        if (asset.regions.empty())
        {
            asset.validationWarnings.push_back(
                "The asset has no region volume meshes; the solver will use body-level fallback material settings.");
        }
        // Region volumes guide per-material tetrahedra; a misplaced volume can otherwise
        // silently leave most of the body using fallback settings.
        for (const auto& region : asset.regions)
        {
            if (!region_is_inside_surface(region.mesh, asset.surfaceMesh))
            {
                asset.validationWarnings.push_back(
                    "Region '" + region.regionId +
                    "' has vertices or face centers outside the surface mesh; verify its placement and scale.");
            }
        }
        return asset;
    }

    std::optional<softphysics::renderengine::MeshData> load_glb_mesh(
        const std::filesystem::path& path, std::string& errorMessage)
    {
        auto asset = load_glb_soft_body_asset(path, errorMessage);
        if (!asset) return std::nullopt;
        return std::move(asset->surfaceMesh);
    }
}
