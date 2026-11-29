#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "../../Physics/PhysicsTypes.h"

namespace softphysics::assets
{
    std::optional<std::vector<softphysics::physics::SoftBodyMaterial>>
    load_soft_body_materials(
        const std::filesystem::path& path,
        std::string& errorMessage);
}
