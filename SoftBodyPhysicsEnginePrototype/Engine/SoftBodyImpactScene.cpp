#include "SoftBodyImpactScene.h"

#include "../Assets/Physics/MaterialLibraryLoader.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <iostream>
#include <limits>
#include <unordered_map>
#include <utility>

namespace softphysics::engine::testbed
{
#ifndef SOFTPHYSICS_TESTBED_MESH_FILENAME
#define SOFTPHYSICS_TESTBED_MESH_FILENAME "RegionalTorsoTest.glb"
#endif

    namespace
    {
        constexpr float GloveRadiusMeters = 0.075f;
        using PhysicsVector3 = physics::Vector3;
        using renderengine::LinearColor;
        using renderengine::MeshData;
        using renderengine::MeshVertex;
        using renderengine::Vector3;

        float dot(Vector3 a, Vector3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
        Vector3 subtract(Vector3 a, Vector3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
        Vector3 cross(Vector3 a, Vector3 b)
        {
            return {a.y * b.z - a.z * b.y,
                    a.z * b.x - a.x * b.z,
                    a.x * b.y - a.y * b.x};
        }
        bool normalize(Vector3& value)
        {
            const float lengthSquared = dot(value, value);
            if (!std::isfinite(lengthSquared) || lengthSquared < 1.0e-12f) return false;
            const float inverseLength = 1.0f / std::sqrt(lengthSquared);
            value.x *= inverseLength;
            value.y *= inverseLength;
            value.z *= inverseLength;
            return true;
        }

        MeshData make_glove_sphere()
        {
            // Temporary procedural sphere keeps the impact test independent of glove art.
            constexpr std::uint32_t ringCount = 12;
            constexpr std::uint32_t segmentCount = 20;
            MeshData mesh;
            mesh.vertices.reserve((ringCount + 1) * (segmentCount + 1));
            mesh.indices.reserve(ringCount * segmentCount * 6);
            const LinearColor color{0.9f, 0.035f, 0.06f, 1.0f};
            for (std::uint32_t ring = 0; ring <= ringCount; ++ring)
            {
                const float latitude = 3.14159265f * static_cast<float>(ring) /
                                       static_cast<float>(ringCount);
                const float y = std::cos(latitude);
                const float radial = std::sin(latitude);
                for (std::uint32_t segment = 0; segment <= segmentCount; ++segment)
                {
                    const float longitude = 6.28318531f * static_cast<float>(segment) /
                                            static_cast<float>(segmentCount);
                    const Vector3 normal{radial * std::cos(longitude), y,
                                         radial * std::sin(longitude)};
                    mesh.vertices.push_back({
                        {normal.x * GloveRadiusMeters, normal.y * GloveRadiusMeters,
                         normal.z * GloveRadiusMeters},
                        {normal.x, normal.y, normal.z}, color});
                }
            }
            for (std::uint32_t ring = 0; ring < ringCount; ++ring)
            {
                for (std::uint32_t segment = 0; segment < segmentCount; ++segment)
                {
                    const std::uint32_t first = ring * (segmentCount + 1) + segment;
                    const std::uint32_t nextRing = first + segmentCount + 1;
                    mesh.indices.insert(mesh.indices.end(),
                        {first, nextRing, first + 1, first + 1, nextRing, nextRing + 1});
                }
            }
            return mesh;
        }

        // A uniform spatial hash limits each render vertex's weld search to nearby points.
        // The old full scan compared every new vertex with all earlier vertices (O(n²)).
        void make_welded_physics_surface(
            const MeshData& mesh,
            std::vector<PhysicsVector3>& physicsVertices,
            std::vector<std::uint32_t>& physicsIndices,
            std::vector<std::uint32_t>& renderToPhysics)
        {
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
                    auto value = std::hash<std::int64_t>{}(cell.x);
                    value ^= std::hash<std::int64_t>{}(cell.y) + 0x9e3779b9u + (value << 6) + (value >> 2);
                    value ^= std::hash<std::int64_t>{}(cell.z) + 0x9e3779b9u + (value << 6) + (value >> 2);
                    return value;
                }
            };
            const auto cell_for = [](PhysicsVector3 point)
            {
                return Cell{
                    static_cast<std::int64_t>(std::floor(point.x / weldDistance)),
                    static_cast<std::int64_t>(std::floor(point.y / weldDistance)),
                    static_cast<std::int64_t>(std::floor(point.z / weldDistance))};
            };

            physicsVertices.clear();
            physicsIndices.clear();
            renderToPhysics.resize(mesh.vertices.size());
            std::unordered_map<Cell, std::vector<std::uint32_t>, CellHash> cells;
            physicsVertices.reserve(mesh.vertices.size());
            cells.reserve(mesh.vertices.size());
            for (std::size_t renderIndex = 0; renderIndex < mesh.vertices.size(); ++renderIndex)
            {
                const auto& source = mesh.vertices[renderIndex].position;
                const PhysicsVector3 position{source[0], source[1], source[2]};
                const Cell cell = cell_for(position);
                std::uint32_t physicsIndex = std::numeric_limits<std::uint32_t>::max();
                for (std::int64_t x = -1; x <= 1 && physicsIndex == std::numeric_limits<std::uint32_t>::max(); ++x)
                {
                    for (std::int64_t y = -1; y <= 1 && physicsIndex == std::numeric_limits<std::uint32_t>::max(); ++y)
                    {
                        for (std::int64_t z = -1; z <= 1 && physicsIndex == std::numeric_limits<std::uint32_t>::max(); ++z)
                        {
                            const auto bucket = cells.find({cell.x + x, cell.y + y, cell.z + z});
                            if (bucket == cells.end()) continue;
                            for (const auto candidate : bucket->second)
                            {
                                const auto& existing = physicsVertices[candidate];
                                const float dx = position.x - existing.x;
                                const float dy = position.y - existing.y;
                                const float dz = position.z - existing.z;
                                if (dx * dx + dy * dy + dz * dz <= weldDistanceSquared)
                                {
                                    physicsIndex = candidate;
                                    break;
                                }
                            }
                        }
                    }
                }
                if (physicsIndex == std::numeric_limits<std::uint32_t>::max())
                {
                    physicsIndex = static_cast<std::uint32_t>(physicsVertices.size());
                    physicsVertices.push_back(position);
                    cells[cell].push_back(physicsIndex);
                }
                renderToPhysics[renderIndex] = physicsIndex;
            }

            physicsIndices.reserve(mesh.indices.size());
            for (const std::uint32_t renderIndex : mesh.indices)
            {
                physicsIndices.push_back(renderToPhysics[renderIndex]);
            }
        }

        void update_render_vertices(
            const MeshData& baseMesh,
            std::span<const PhysicsVector3> simulatedPositions,
            std::span<const std::uint32_t> renderToPhysics,
            std::span<const PhysicsVector3> materialDebugColors,
            bool showMaterialDebug,
            std::vector<MeshVertex>& renderVertices)
        {
            renderVertices = baseMesh.vertices;
            if (renderToPhysics.size() != renderVertices.size() ||
                std::any_of(renderToPhysics.begin(), renderToPhysics.end(),
                    [&](std::uint32_t index) { return index >= simulatedPositions.size(); }))
            {
                return;
            }
            for (std::size_t index = 0; index < renderVertices.size(); ++index)
            {
                const auto& position = simulatedPositions[renderToPhysics[index]];
                renderVertices[index].position = {position.x, position.y, position.z};
                if (showMaterialDebug && renderToPhysics[index] < materialDebugColors.size())
                {
                    const auto& color = materialDebugColors[renderToPhysics[index]];
                    renderVertices[index].color = {color.x, color.y, color.z, 1.0f};
                }
            }

            // Recompute normals after deformation so the renderer shades the warped surface.
            std::vector<Vector3> accumulatedNormals(renderVertices.size());
            for (std::size_t index = 0; index + 2 < baseMesh.indices.size(); index += 3)
            {
                const auto i0 = baseMesh.indices[index];
                const auto i1 = baseMesh.indices[index + 1];
                const auto i2 = baseMesh.indices[index + 2];
                const auto point = [&renderVertices](std::uint32_t vertex)
                {
                    const auto& p = renderVertices[vertex].position;
                    return Vector3{p[0], p[1], p[2]};
                };
                const Vector3 faceNormal = cross(subtract(point(i1), point(i0)),
                                                 subtract(point(i2), point(i0)));
                for (const auto vertex : {i0, i1, i2})
                {
                    auto& normal = accumulatedNormals[vertex];
                    normal.x += faceNormal.x;
                    normal.y += faceNormal.y;
                    normal.z += faceNormal.z;
                }
            }
            for (std::size_t index = 0; index < renderVertices.size(); ++index)
            {
                if (normalize(accumulatedNormals[index]))
                {
                    renderVertices[index].normal = {accumulatedNormals[index].x,
                                                    accumulatedNormals[index].y,
                                                    accumulatedNormals[index].z};
                }
            }
        }
    }

    bool SoftBodyImpactScene::initialize(
        renderengine::IRenderEngine& renderer,
        const std::filesystem::path& assetDirectory)
    {
        const auto torsoPath = assetDirectory / "meshes" / SOFTPHYSICS_TESTBED_MESH_FILENAME;
        std::string assetError;
        auto torsoData = assets::load_glb_soft_body_asset(torsoPath, assetError);
        if (!torsoData)
        {
            std::cerr << "Could not load torso mesh at " << torsoPath.string()
                      << ": " << assetError << "\n";
            return false;
        }
        if (torsoData->tetrahedralizationMethod != "center_fan")
        {
            std::cerr << "The torso requests tetrahedralization method '"
                      << torsoData->tetrahedralizationMethod
                      << "', but only 'center_fan' is currently implemented.\n";
            return false;
        }
        for (const auto& warning : torsoData->validationWarnings)
        {
            std::cerr << "Asset validation warning: " << warning << "\n";
        }
        std::cout << "Tetrahedralization method: "
                  << torsoData->tetrahedralizationMethod << "\n";
        torsoBaseMesh_ = std::move(torsoData->surfaceMesh);
        rotateSurface180Degrees_ = torsoData->surfaceHasSkinning;
        if (!torsoBaseMesh_.vertices.empty())
        {
            const auto& first = torsoBaseMesh_.vertices.front().position;
            surfaceBounds_ = {{first[0], first[1], first[2]},
                              {first[0], first[1], first[2]}};
            for (const auto& vertex : torsoBaseMesh_.vertices)
            {
                surfaceBounds_.minimum.x = std::min(surfaceBounds_.minimum.x, vertex.position[0]);
                surfaceBounds_.minimum.y = std::min(surfaceBounds_.minimum.y, vertex.position[1]);
                surfaceBounds_.minimum.z = std::min(surfaceBounds_.minimum.z, vertex.position[2]);
                surfaceBounds_.maximum.x = std::max(surfaceBounds_.maximum.x, vertex.position[0]);
                surfaceBounds_.maximum.y = std::max(surfaceBounds_.maximum.y, vertex.position[1]);
                surfaceBounds_.maximum.z = std::max(surfaceBounds_.maximum.z, vertex.position[2]);
            }
        }
        if (rotateSurface180Degrees_)
        {
            // Turn the skinned Genesis figure toward the testbed camera around Y-up.
            const auto unrotatedBounds = surfaceBounds_;
            surfaceBounds_.minimum.x = -unrotatedBounds.maximum.x;
            surfaceBounds_.maximum.x = -unrotatedBounds.minimum.x;
            surfaceBounds_.minimum.z = -unrotatedBounds.maximum.z;
            surfaceBounds_.maximum.z = -unrotatedBounds.minimum.z;
        }
        // The glove remains on the same world-space (+Z) side; only aim at the
        // rotated figure's actual bounds rather than rotating the glove with it.
        gloveBounds_ = surfaceBounds_;
        std::cout << "Imported " << torsoData->regions.size() << " material region volume(s):\n";
        for (const auto& region : torsoData->regions)
        {
            std::cout << "  " << region.regionId << " (material_id: "
                      << (region.materialId.empty() ? "missing" : region.materialId)
                      << ", " << region.mesh.vertices.size() << " vertices)\n";
        }

        const auto materialPath = assetDirectory / "physics" / "materials.csv";
        std::string materialError;
        auto materials = assets::load_soft_body_materials(materialPath, materialError);
        if (!materials)
        {
            std::cerr << "Could not load soft-body materials at " << materialPath.string()
                      << ": " << materialError << "\n";
            return false;
        }
        for (const auto& material : *materials)
        {
            std::cout << "  material " << material.materialId
                      << " (stretch compliance " << material.stretchCompliance
                      << ", volume compliance " << material.volumeCompliance << ")\n";
        }

        std::vector<PhysicsVector3> physicsVertices;
        std::vector<std::uint32_t> physicsIndices;
        make_welded_physics_surface(torsoBaseMesh_, physicsVertices, physicsIndices,
                                    renderToPhysics_);
        std::vector<physics::RegionVolume> regions;
        regions.reserve(torsoData->regions.size());
        for (const auto& sourceRegion : torsoData->regions)
        {
            physics::RegionVolume region;
            region.regionId = sourceRegion.regionId;
            region.materialId = sourceRegion.materialId;
            region.triangleIndices = sourceRegion.mesh.indices;
            region.vertices.reserve(sourceRegion.mesh.vertices.size());
            for (const auto& vertex : sourceRegion.mesh.vertices)
            {
                region.vertices.push_back({vertex.position[0], vertex.position[1],
                                           vertex.position[2]});
            }
            regions.push_back(std::move(region));
        }
        for (const auto& region : regions)
        {
            const bool hasMaterial = std::any_of(materials->begin(), materials->end(),
                [&region](const auto& material) { return material.materialId == region.materialId; });
            if (!hasMaterial)
            {
                std::cerr << "Region '" << region.regionId << "' references unknown material_id '"
                          << region.materialId << "'; the default material settings will be used.\n";
            }
        }

        std::string physicsError;
        physics::SoftBodyConfig config;
        config.gravityScale = 1.0f;
        if (torsoData->surfaceHasSkinning)
        {
            physicsError = "the surface is skinned, and skeleton-aware volumetric physics is not implemented";
            std::cerr << "Soft-body physics is disabled for this asset: " << physicsError
                      << ". The surface will render in its undeformed pose.\n";
            physicsReady_ = false;
        }
        else if (!torsoSimulation_.initialize(physicsVertices, physicsIndices, config,
                                              regions, *materials, physicsError))
        {
            // Keep the imported asset available for rendering and camera inspection.
            std::cerr << "Soft-body physics is disabled for this asset: " << physicsError
                      << " The surface will render in its undeformed pose.\n";
            physicsReady_ = false;
        }
        else
        {
            physicsReady_ = true;
            std::cout << "Initial region coverage (generated tetrahedra):\n";
            for (const auto& coverage : torsoSimulation_.region_coverage())
            {
                std::cout << "  " << coverage.regionId << " (material_id: "
                          << (coverage.materialId.empty() ? "missing" : coverage.materialId)
                          << "): " << coverage.tetrahedraAssigned << " tetrahedra assigned\n";
                if (coverage.tetrahedraAssigned == 0)
                {
                    std::cerr << "Asset validation warning: region '" << coverage.regionId
                              << "' did not match any generated tetrahedra; check its placement and scale.\n";
                }
            }
        }
        torsoDeformedVertices_ = torsoBaseMesh_.vertices;
        torsoMesh_ = renderer.create_mesh(torsoBaseMesh_);
        if (!torsoMesh_)
        {
            std::cerr << "Could not upload the imported torso mesh.\n";
            return false;
        }
        gloveMesh_ = renderer.create_mesh(make_glove_sphere());
        if (!gloveMesh_)
        {
            std::cerr << "Could not create the procedural glove sphere.\n";
            return false;
        }
        std::cout << "Loaded torso mesh with " << torsoBaseMesh_.vertices.size()
                  << " vertices and " << torsoBaseMesh_.indices.size() << " indices.\n";
        std::cout << "Press M for material colors.\n";
        return true;
    }

    bool SoftBodyImpactScene::draw(
        renderengine::IRenderEngine& renderer,
        physics::Vector3 glovePosition,
        bool showMaterialDebug)
    {
        if (physicsReady_)
        {
            update_render_vertices(torsoBaseMesh_, torsoSimulation_.surface_positions(),
                                   renderToPhysics_, torsoSimulation_.surface_debug_colors(),
                                   showMaterialDebug, torsoDeformedVertices_);
            if (!renderer.update_mesh_vertices(torsoMesh_, torsoDeformedVertices_))
            {
                std::cerr << "Could not update the deformed torso vertices.\n";
                return false;
            }
        }
        renderengine::Transform3D torsoTransform;
        if (rotateSurface180Degrees_)
        {
            constexpr float Pi = 3.14159265358979323846f;
            torsoTransform.rotationRadians.y = Pi;
        }
        renderer.draw_mesh(torsoMesh_, torsoTransform);
        renderengine::Transform3D gloveTransform;
        gloveTransform.position = {glovePosition.x, glovePosition.y, glovePosition.z};
        renderer.draw_mesh(gloveMesh_, gloveTransform);
        return true;
    }

    void SoftBodyImpactScene::shutdown(renderengine::IRenderEngine& renderer) noexcept
    {
        if (torsoMesh_) renderer.destroy_mesh(torsoMesh_);
        if (gloveMesh_) renderer.destroy_mesh(gloveMesh_);
        torsoMesh_ = {};
        gloveMesh_ = {};
        torsoBaseMesh_ = {};
        torsoDeformedVertices_.clear();
        renderToPhysics_.clear();
        surfaceBounds_ = {};
        gloveBounds_ = {};
        physicsReady_ = false;
        rotateSurface180Degrees_ = false;
    }
}
