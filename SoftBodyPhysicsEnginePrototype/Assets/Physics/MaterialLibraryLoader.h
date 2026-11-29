#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "../../Physics/PhysicsTypes.h"

namespace softphysics::assets
{
    /// Loads material definitions from the project's CSV material library.
    /// Returns empty and sets errorMessage for unreadable or invalid input.
    /// @param path Filesystem path to the CSV material library.
    /// @param errorMessage Receives a diagnostic if the file cannot be loaded or parsed.
    /// @return Material definitions on success; empty on failure.
    std::optional<std::vector<softphysics::physics::SoftBodyMaterial>>
    load_soft_body_materials(
        const std::filesystem::path& path,
        std::string& errorMessage);
}
