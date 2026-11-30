#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "../../RenderEngine/RenderTypes.h"

namespace softphysics::assets
{
    /// Physics fields attached to one exported surface vertex.
    struct SurfacePhysicsWeights
    {
        /// Relative compliance authored in Blender; zero is firmer, one is softer.
        float softnessBase = 0.48f;
        /// How strongly runtime muscle activation may stiffen this point, from zero to one.
        float braceResponse = 0.0f;
    };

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
        /// Optional per-render-vertex physics values decoded from glTF COLOR_1.
        /// An empty vector means the asset did not provide the physics attribute.
        std::vector<SurfacePhysicsWeights> surfacePhysicsWeights;
        std::vector<SoftBodyRegionVolume> regions;
        std::vector<std::string> validationWarnings;
        /// True when the selected surface is bound to a glTF skeleton.
        bool surfaceHasSkinning = false;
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
