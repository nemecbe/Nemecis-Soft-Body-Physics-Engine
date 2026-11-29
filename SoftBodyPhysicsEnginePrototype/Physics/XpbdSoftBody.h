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
    struct SoftBodyConfig
    {
        // SI units are used throughout: kilograms, meters, seconds, and newtons.
        // Total body mass; the solver distributes it over generated tetrahedra by volume.
        float totalMassKg = 18.0f;
        // Velocity damping per second; larger values make motion settle sooner.
        float damping = 2.0f;
        // Fallback stretch compliance for tetrahedra without a recognized material ID.
        // It controls how readily edge lengths change; higher compliance is softer.
        float stretchCompliance = 0.0001f;
        // Fallback volume compliance for untagged tetrahedra; higher values allow
        // more compression or expansion instead of preserving the tetrahedron volume.
        float volumeCompliance = 1.0e-11f;
        // Region material presets. Higher XPBD compliance means a softer response.
        // Used by edges and tetrahedra assigned the soft_tissue material ID.
        float softTissueStretchCompliance = 0.0004f;
        // Volume preservation compliance for soft_tissue tetrahedra.
        float softTissueVolumeCompliance = 4.0e-11f;
        // Used by edges and tetrahedra assigned the firm_tissue material ID.
        float firmTissueStretchCompliance = 0.00005f;
        // Volume preservation compliance for firm_tissue tetrahedra.
        float firmTissueVolumeCompliance = 5.0e-12f;
        // Normal force per meter of penetration used by the local contact response.
        float contactStiffness = 300.0f;
        // Upper bound for local contact forces, in newtons.
        float maximumContactForce = 12.0f;
        // Radius around impact contact over which its force is distributed to vertices.
        float contactRadius = 0.13f;
        // Surface vertices this far above the body's lowest point start anchored.
        float anchoredBottomBand = 0.025f;
        // Impact impulse threshold that releases the temporary bottom anchors, in N·s.
        float balanceReleaseImpulseNs = 0.8f;
        // Per-object multiplier for world gravity; zero makes this body weightless.
        float gravityScale = 1.0f;
        // XPBD constraint passes per fixed step; more improves constraint convergence
        // at additional CPU cost.
        std::uint32_t solverIterations = 6;
    };

    // A first volumetric XPBD body; the current center-fan tetrahedralization
    // assumes a closed surface that is approximately star-shaped.
    class XpbdSoftBody final
    {
    public:
        bool initialize(
            std::span<const Vector3> surfaceVertices,
            std::span<const std::uint32_t> triangleIndices,
            const SoftBodyConfig& config,
            std::span<const RegionVolume> regions,
            std::string& errorMessage);

        [[nodiscard]] std::optional<Contact> collide_sphere(
            const SphereCollider& sphere,
            Vector3 sphereVelocity = {}) const;
        void add_contact(const Contact& contact);
        void step(float fixedDeltaSeconds, Vector3 gravityAcceleration);
        void reset() noexcept;

        [[nodiscard]] std::span<const Vector3> surface_positions() const noexcept;
        [[nodiscard]] std::span<const Vector3> surface_debug_colors() const noexcept;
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
        std::size_t surfaceVertexCount_ = 0;
        float groundY_ = 0.0f;
        bool supportReleased_ = false;
        bool initialized_ = false;

        void release_support();
        void solve_contact(Contact& contact);
    };
}
