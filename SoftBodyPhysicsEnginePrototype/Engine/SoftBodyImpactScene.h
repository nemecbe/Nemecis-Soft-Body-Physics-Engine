#pragma once

#include <filesystem>
#include <vector>

#include "../Physics/XpbdSoftBody.h"
#include "../RenderEngine/IRenderEngine.h"
#include "../Assets/Gltf/GlbMeshLoader.h"

namespace softphysics::engine::testbed
{
    // Owns the imported torso, its simulation, and the procedural glove render mesh.
    class SoftBodyImpactScene final
    {
    public:
        bool initialize(
            renderengine::IRenderEngine& renderer,
            const std::filesystem::path& assetDirectory);
        void shutdown(renderengine::IRenderEngine& renderer) noexcept;
        bool draw(
            renderengine::IRenderEngine& renderer,
            physics::Vector3 glovePosition,
            bool showMaterialDebug);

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
