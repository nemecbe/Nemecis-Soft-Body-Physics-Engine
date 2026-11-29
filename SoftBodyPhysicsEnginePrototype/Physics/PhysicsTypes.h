#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace softphysics::physics
{
    struct Vector3
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    struct Aabb
    {
        Vector3 minimum{};
        Vector3 maximum{};
    };

    struct SphereCollider
    {
        Vector3 center{};
        float radius = 0.0f;
    };

    // Static closed mesh used to assign a material to generated soft-body tetrahedra.
    struct RegionVolume
    {
        std::string regionId;
        std::string materialId;
        std::vector<Vector3> vertices;
        std::vector<std::uint32_t> triangleIndices;
    };

    // Reusable data-driven material referenced by a region's material_id.
    struct SoftBodyMaterial
    {
        std::string materialId;
        float stretchCompliance = 0.0001f;
        float volumeCompliance = 1.0e-11f;
        Vector3 debugColor{0.55f, 0.55f, 0.55f};
    };

    // Reports how many generated tetrahedra were assigned to each authored region.
    struct RegionCoverage
    {
        std::string regionId;
        std::string materialId;
        std::size_t tetrahedraAssigned = 0;
    };

    struct Contact
    {
        Vector3 point{};
        // Points from the torso surface toward the sphere; body response uses -normal.
        Vector3 normal{};
        Vector3 relativeVelocity{};
        float penetration = 0.0f;
        float normalImpulse = 0.0f;
        // Tangential impulse transferred to the body models the glove's hook/shear motion.
        Vector3 tangentialImpulse{};
        std::array<std::uint32_t, 3> surfaceVertices{};
        std::array<float, 3> surfaceWeights{};
        Vector3 colliderCenter{};
        float colliderRadius = 0.0f;
        float maximumContactForceNewtons = 12.0f;
        bool hasSurfaceFeature = false;
    };
}
