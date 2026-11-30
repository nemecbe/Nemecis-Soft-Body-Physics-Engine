#pragma once

#include <filesystem>
#include <vector>

#include "../Physics/XpbdSoftBody.h"
#include "../RenderEngine/IRenderEngine.h"
#include "../Assets/Gltf/GlbMeshLoader.h"

namespace softphysics::engine::testbed
{
    /// Testbed scene that owns the imported torso, simulation, and glove render mesh.
    class SoftBodyImpactScene final
    {
    public:
        /// Loads testbed assets, initializes the torso simulation, and uploads scene meshes.
        /// @param renderer Renderer that will own the scene mesh resources.
        /// @param assetDirectory Directory containing meshes and physics data.
        /// @return True when the asset, simulation, and renderer resources are ready.
        bool initialize(
            renderengine::IRenderEngine& renderer,
            const std::filesystem::path& assetDirectory);
        /// Releases scene-owned renderer resources and clears imported mesh data.
        /// @param renderer Renderer that created the scene meshes.
        void shutdown(renderengine::IRenderEngine& renderer) noexcept;
        /// Updates the deformed torso mesh and draws it with the scripted glove.
        /// @param renderer Renderer used to upload and draw the scene meshes.
        /// @param glovePosition Current world-space glove position.
        /// @param showMaterialDebug Whether to color the surface by assigned material.
        /// @return True when the updated mesh is drawn successfully.
        bool draw(
            renderengine::IRenderEngine& renderer,
            physics::Vector3 glovePosition,
            bool showMaterialDebug);

        /// Returns the scene's mutable torso simulation for the punch controller.
        /// @return Reference to the owned torso simulation.
        [[nodiscard]] physics::XpbdSoftBody& torso() noexcept { return torsoSimulation_; }
        /// Returns bounds of the imported render surface, even when physics is unavailable.
        /// @return World-space bounds of the loaded surface mesh.
        [[nodiscard]] physics::Aabb surface_bounds() const noexcept { return surfaceBounds_; }
        /// Returns world-space bounds used to aim the glove from the unchanged +Z side.
        /// @return Bounds after the figure's display-facing turn.
        [[nodiscard]] physics::Aabb glove_target_bounds() const noexcept { return gloveBounds_; }
        /// Returns the testbed punch height as a fraction of this asset's height.
        /// @return Upper-torso target fraction for Genesis, or midpoint for the prototype torso.
        [[nodiscard]] float punch_target_height_fraction() const noexcept
        {
            return rotateSurface180Degrees_ ? 0.68f : 0.5f;
        }
        /// Returns the small visual inset used to make glove contact apparent.
        /// @return Contact inset in meters.
        [[nodiscard]] float punch_contact_inset_meters() const noexcept
        {
            return rotateSurface180Degrees_ ? 0.07f : 0.008f;
        }
        /// Reports whether the imported surface produced a valid soft-body simulation.
        /// @return True when XPBD physics initialized successfully.
        [[nodiscard]] bool has_physics() const noexcept { return physicsReady_; }

    private:
        renderengine::MeshHandle torsoMesh_{};
        renderengine::MeshHandle gloveMesh_{};
        renderengine::MeshData torsoBaseMesh_;
        std::vector<renderengine::MeshVertex> torsoDeformedVertices_;
        std::vector<std::uint32_t> renderToPhysics_;
        physics::XpbdSoftBody torsoSimulation_;
        physics::Aabb surfaceBounds_{};
        physics::Aabb gloveBounds_{};
        bool physicsReady_ = false;
        bool rotateSurface180Degrees_ = false;
    };
}
