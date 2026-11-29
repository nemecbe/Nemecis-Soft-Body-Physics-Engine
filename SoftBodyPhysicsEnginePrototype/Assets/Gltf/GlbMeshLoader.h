#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "../../RenderEngine/RenderTypes.h"

namespace softphysics::assets
{
    struct SoftBodyRegionVolume
    {
        std::string regionId;
        std::string materialId;
        softphysics::renderengine::MeshData mesh;
    };

    struct SoftBodyGlbAsset
    {
        softphysics::renderengine::MeshData surfaceMesh;
        std::vector<SoftBodyRegionVolume> regions;
        std::vector<std::string> validationWarnings;
        // Optional surface custom property; the current and legacy default is center_fan.
        std::string tetrahedralizationMethod = "center_fan";
    };

    // Reads one visible surface plus optional region-volume meshes from a GLB.
    std::optional<SoftBodyGlbAsset> load_glb_soft_body_asset(
        const std::filesystem::path& path,
        std::string& errorMessage);

    // Convenience wrapper for assets that only need their visible mesh.
    std::optional<softphysics::renderengine::MeshData> load_glb_mesh(
        const std::filesystem::path& path,
        std::string& errorMessage);
}
