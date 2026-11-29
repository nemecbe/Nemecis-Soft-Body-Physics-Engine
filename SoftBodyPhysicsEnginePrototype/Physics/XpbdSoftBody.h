#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "PhysicsTypes.h"

namespace softphysics::physics
{
    /// Per-body solver, mass, support, and contact settings.
    struct SoftBodyConfig
    {
        /// Total body mass in kilograms, distributed across generated tetrahedra by volume.
        float totalMassKg = 18.0f;
        /// Velocity damping per second; larger values make motion settle sooner.
        float damping = 2.0f;
        /// Fallback edge-length compliance for tetrahedra without a matching material.
        float stretchCompliance = 0.0001f;
        /// Fallback volume compliance; higher values allow more compression or expansion.
        float volumeCompliance = 1.0e-11f;
        /// Normal force per meter of penetration used by local contact response.
        float contactStiffness = 300.0f;
        /// Upper bound for local contact force in newtons.
        float maximumContactForce = 12.0f;
        /// Radius around impact contact over which force is distributed to vertices.
        float contactRadius = 0.13f;
        /// Surface vertices within this height of the body's lowest point start anchored.
        float anchoredBottomBand = 0.025f;
        /// Impact impulse threshold in newton-seconds that releases temporary bottom anchors.
        float balanceReleaseImpulseNs = 0.8f;
        /// Per-object multiplier for world gravity; zero disables gravity for this body.
        float gravityScale = 1.0f;
        /// XPBD constraint passes per fixed step; more passes cost more CPU time.
        std::uint32_t solverIterations = 6;
    };

    /// Volumetric XPBD soft body using a center-fan tetrahedralization.
    /// The current tetrahedralizer expects a closed, approximately star-shaped surface.
    class XpbdSoftBody final
    {
    public:
        /// Builds the soft body from a closed triangle surface and optional material regions.
        /// Reports invalid input or an unusable tetrahedralization through errorMessage.
        /// @param surfaceVertices Model-space positions for the rendered surface.
        /// @param triangleIndices Triangle-list indices into surfaceVertices.
        /// @param config Per-body mass, compliance, damping, and contact settings.
        /// @param regions Closed helper volumes used to assign materials to generated tetrahedra.
        /// @param materials Material definitions referenced by each region's materialId.
        /// @param errorMessage Receives a diagnostic when initialization fails.
        /// @return True when a usable soft-body simulation is created.
        bool initialize(
            std::span<const Vector3> surfaceVertices,
            std::span<const std::uint32_t> triangleIndices,
            const SoftBodyConfig& config,
            std::span<const RegionVolume> regions,
            std::span<const SoftBodyMaterial> materials,
            std::string& errorMessage);

        /// Finds the closest surface contact for a sphere collider, if one exists.
        /// @param sphere Sphere center and radius in world space.
        /// @param sphereVelocity Sphere velocity in world units per second.
        /// @return The closest contact, or empty if there is no overlap.
        [[nodiscard]] std::optional<Contact> collide_sphere(
            const SphereCollider& sphere,
            Vector3 sphereVelocity = {}) const;
        /// Queues a contact impulse and force for the next simulation step.
        /// @param contact Contact point, normal, impulses, and collider data.
        void add_contact(const Contact& contact);
        /// Advances the solver by one fixed step under the supplied world gravity.
        /// @param fixedDeltaSeconds Duration of the simulation step in seconds.
        /// @param gravityAcceleration World gravity in meters per second squared.
        void step(float fixedDeltaSeconds, Vector3 gravityAcceleration);
        /// Restores rest positions, velocities, and temporary support state.
        void reset() noexcept;

        /// Returns positions for the rendered surface vertices only.
        /// @return A view into the current surface positions, valid until the next mutation.
        [[nodiscard]] std::span<const Vector3> surface_positions() const noexcept;
        /// Returns per-surface-vertex diagnostic colors assigned from materials.
        /// @return A view into the surface debug colors.
        [[nodiscard]] std::span<const Vector3> surface_debug_colors() const noexcept;
        /// Returns the number of generated tetrahedra assigned to each region.
        /// @return A view into the region coverage report.
        [[nodiscard]] std::span<const RegionCoverage> region_coverage() const noexcept;
        /// Computes current world-space bounds for the rendered surface.
        /// @return The minimum and maximum current surface positions.
        [[nodiscard]] Aabb surface_bounds() const noexcept;

    private:
        struct DistanceConstraint
        {
            std::uint32_t a = 0;
            std::uint32_t b = 0;
            float restLength = 0.0f;
            float lambda = 0.0f;
            float stretchCompliance = 0.0001f;
        };

        struct Tetrahedron
        {
            std::uint32_t a = 0;
            std::uint32_t b = 0;
            std::uint32_t c = 0;
            std::uint32_t d = 0;
            float restVolume = 0.0f;
            float lambda = 0.0f;
            float volumeCompliance = 1.0e-11f;
            float stretchCompliance = 0.0001f;
            Vector3 debugColor{0.55f, 0.55f, 0.55f};
        };

        void solve_distance(DistanceConstraint& constraint, float alpha);
        void solve_volume(Tetrahedron& tetrahedron, float alpha);

        SoftBodyConfig config_{};
        std::vector<Vector3> positions_;
        std::vector<Vector3> restPositions_;
        std::vector<Vector3> surfaceDebugColors_;
        std::vector<Vector3> velocities_;
        std::vector<Vector3> externalForces_;
        std::vector<float> inverseMasses_;
        std::vector<float> freeInverseMasses_;
        std::vector<bool> anchoredVertices_;
        std::vector<std::uint32_t> surfaceIndices_;
        std::vector<Contact> pendingContacts_;
        std::vector<DistanceConstraint> distanceConstraints_;
        std::vector<Tetrahedron> tetrahedra_;
        std::vector<RegionCoverage> regionCoverage_;
        std::size_t surfaceVertexCount_ = 0;
        float groundY_ = 0.0f;
        bool supportReleased_ = false;
        bool initialized_ = false;

        void release_support();
        void solve_contact(Contact& contact);
    };
}
