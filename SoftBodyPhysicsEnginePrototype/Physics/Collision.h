#pragma once

#include <optional>

#include "PhysicsTypes.h"

namespace softphysics::physics
{
    /// Computes a sphere-to-AABB contact used as a broad-phase collision proxy.
    /// The returned normal points from the box toward the sphere.
    /// @param sphere World-space sphere collider.
    /// @param box Axis-aligned box used as the broad-phase target.
    /// @param sphereVelocity Sphere velocity in world units per second.
    /// @return Contact data when the sphere overlaps the box; empty otherwise.
    [[nodiscard]] std::optional<Contact> collide_sphere_aabb(
        const SphereCollider& sphere,
        const Aabb& box,
        Vector3 sphereVelocity);
}
