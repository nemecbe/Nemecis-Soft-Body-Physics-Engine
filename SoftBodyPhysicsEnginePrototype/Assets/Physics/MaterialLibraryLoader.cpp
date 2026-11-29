#include "MaterialLibraryLoader.h"

#include <cmath>
#include <exception>
#include <fstream>
#include <sstream>
#include <unordered_set>
#include <utility>

namespace
{
    std::string trim(std::string value)
    {
        const auto first = value.find_first_not_of(" \t\r\n");
        if (first == std::string::npos)
        {
            return {};
        }
        const auto last = value.find_last_not_of(" \t\r\n");
        return value.substr(first, last - first + 1);
    }

    bool parse_number(const std::string& token, float& result)
    {
        try
        {
            std::size_t parsedLength = 0;
            result = std::stof(token, &parsedLength);
            return parsedLength == token.size() && std::isfinite(result);
        }
        catch (const std::exception&)
        {
            return false;
        }
    }
}

namespace softphysics::assets
{
    std::optional<std::vector<softphysics::physics::SoftBodyMaterial>>
    load_soft_body_materials(
        const std::filesystem::path& path,
        std::string& errorMessage)
    {
        std::ifstream input(path);
        if (!input)
        {
            errorMessage = "Could not open the soft-body material library.";
            return std::nullopt;
        }

        std::vector<softphysics::physics::SoftBodyMaterial> materials;
        std::unordered_set<std::string> knownIds;
        std::string line;
        std::size_t lineNumber = 0;
        while (std::getline(input, line))
        {
            ++lineNumber;
            line = trim(std::move(line));
            if (line.empty() || line.front() == '#')
            {
                continue;
            }

            std::vector<std::string> fields;
            std::stringstream row(line);
            std::string field;
            while (std::getline(row, field, ','))
            {
                fields.push_back(trim(std::move(field)));
            }
            if (fields.size() != 6)
            {
                errorMessage = "Material library line " + std::to_string(lineNumber) +
                               " must contain six comma-separated fields.";
                return std::nullopt;
            }
            if (fields[0] == "material_id")
            {
                continue;
            }
            if (fields[0].empty() || !knownIds.insert(fields[0]).second)
            {
                errorMessage = "Material library line " + std::to_string(lineNumber) +
                               " has an empty or duplicate material_id.";
                return std::nullopt;
            }

            softphysics::physics::SoftBodyMaterial material;
            material.materialId = fields[0];
            if (!parse_number(fields[1], material.stretchCompliance) ||
                !parse_number(fields[2], material.volumeCompliance) ||
                !parse_number(fields[3], material.debugColor.x) ||
                !parse_number(fields[4], material.debugColor.y) ||
                !parse_number(fields[5], material.debugColor.z) ||
                material.stretchCompliance < 0.0f || material.volumeCompliance < 0.0f ||
                material.debugColor.x < 0.0f || material.debugColor.x > 1.0f ||
                material.debugColor.y < 0.0f || material.debugColor.y > 1.0f ||
                material.debugColor.z < 0.0f || material.debugColor.z > 1.0f)
            {
                errorMessage = "Material library line " + std::to_string(lineNumber) +
                               " contains an invalid compliance or debug color.";
                return std::nullopt;
            }
            materials.push_back(std::move(material));
        }

        if (materials.empty())
        {
            errorMessage = "The soft-body material library contains no material definitions.";
            return std::nullopt;
        }
        return materials;
    }
}
