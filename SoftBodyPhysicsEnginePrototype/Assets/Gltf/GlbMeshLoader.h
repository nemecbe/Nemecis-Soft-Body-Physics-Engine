#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "../../RenderEngine/RenderTypes.h"

namespace softphysics::assets
{
    /// A non-rendered closed mesh that assigns material properties to body volume.
    struct SoftBodyRegionVolume
    {
        /// Asset-local region name loaded from the region_id extra.
        std::string regionId;
        /// Material-library identifier loaded from the material_id extra.
        std::string materialId;
        softphysics::renderengine::MeshData mesh;
    };

    /// Imported surface mesh, region volumes, and asset-level physics metadata.
    struct SoftBodyGlbAsset
    {
        softphysics::renderengine::MeshData surfaceMesh;
        std::vector<SoftBodyRegionVolume> regions;
        std::vector<std::string> validationWarnings;
        /// Surface tetrahedralization method; defaults to center_fan for legacy assets.
        std::string tetrahedralizationMethod = "center_fan";
    };

    /// Loads and validates a soft-body GLB containing one surface and optional regions.
    /// On failure, returns empty and writes a diagnostic to errorMessage.
    /// @param path Filesystem path to the binary glTF asset.
    /// @param errorMessage Receives a diagnostic if loading or validation fails.
    /// @return Imported asset data on success; empty on failure.
    std::optional<SoftBodyGlbAsset> load_glb_soft_body_asset(
        const std::filesystem::path& path,
        std::string& errorMessage);

    /// Loads only the visible surface mesh from a soft-body GLB.
    /// @param path Filesystem path to the binary glTF asset.
    /// @param errorMessage Receives a diagnostic if loading fails.
    /// @return Surface mesh data on success; empty on failure.
    std::optional<softphysics::renderengine::MeshData> load_glb_mesh(
        const std::filesystem::path& path,
        std::string& errorMessage);
}
