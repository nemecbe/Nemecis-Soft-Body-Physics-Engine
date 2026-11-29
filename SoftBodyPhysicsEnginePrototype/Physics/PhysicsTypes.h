#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace softphysics::physics
{
    /// Three-dimensional vector in engine world units, currently meters.
    struct Vector3
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    /// Axis-aligned bounds used by broad-phase collision and scene queries.
    struct Aabb
    {
        /// Minimum corner on each world-space axis.
        Vector3 minimum{};
        /// Maximum corner on each world-space axis.
        Vector3 maximum{};
    };

    /// Spherical collider described by its world-space center and radius.
    struct SphereCollider
    {
        /// Center in world space.
        Vector3 center{};
        /// Radius in world units.
        float radius = 0.0f;
    };

    /// Static closed mesh used to assign material settings to generated tetrahedra.
    struct RegionVolume
    {
        /// Stable asset-local name for this material region.
        std::string regionId;
        /// Lookup key for a SoftBodyMaterial definition.
        std::string materialId;
        /// Region mesh positions in the same model space as the surface.
        std::vector<Vector3> vertices;
        /// Triangle-list indices into vertices.
        std::vector<std::uint32_t> triangleIndices;
    };

    /// Reusable material properties referenced by a region's material_id.
    struct SoftBodyMaterial
    {
        /// Identifier matching material_id in the asset or material library.
        std::string materialId;
        /// XPBD edge-length compliance; larger values allow more stretch.
        float stretchCompliance = 0.0001f;
        /// XPBD volume compliance; larger values allow greater volume change.
        float volumeCompliance = 1.0e-11f;
        /// Color used to visualize this material in the testbed.
        Vector3 debugColor{0.55f, 0.55f, 0.55f};
    };

    /// Number of generated tetrahedra assigned to an authored region at initialization.
    struct RegionCoverage
    {
        std::string regionId;
        std::string materialId;
        std::size_t tetrahedraAssigned = 0;
    };

    /// Contact data transferred from a collider into a soft-body simulation.
    struct Contact
    {
        /// World-space contact point.
        Vector3 point{};
        /// Contact normal points from the surface toward the sphere.
        Vector3 normal{};
        /// Collider velocity relative to the soft-body surface at contact.
        Vector3 relativeVelocity{};
        /// Positive distance the collider overlaps the surface, in world units.
        float penetration = 0.0f;
        /// Normal impulse applied at first contact, in newton-seconds.
        float normalImpulse = 0.0f;
        /// Tangential impulse models friction or shear across the contact surface.
        Vector3 tangentialImpulse{};
        /// Indices of the three surface vertices supporting this contact point.
        std::array<std::uint32_t, 3> surfaceVertices{};
        /// Barycentric weights for surfaceVertices; sum to approximately one.
        std::array<float, 3> surfaceWeights{};
        /// Sphere center used by the non-penetration constraint.
        Vector3 colliderCenter{};
        /// Sphere radius used by the non-penetration constraint.
        float colliderRadius = 0.0f;
        /// Per-contact cap on the normal force in newtons.
        float maximumContactForceNewtons = 12.0f;
        /// Indicates whether surface feature indices and weights are populated.
        bool hasSurfaceFeature = false;
    };
}
