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

    private:
        renderengine::MeshHandle torsoMesh_{};
        renderengine::MeshHandle gloveMesh_{};
        renderengine::MeshData torsoBaseMesh_;
        std::vector<renderengine::MeshVertex> torsoDeformedVertices_;
        std::vector<std::uint32_t> renderToPhysics_;
        physics::XpbdSoftBody torsoSimulation_;
    };
}
