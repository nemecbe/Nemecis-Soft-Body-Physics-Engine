// Window Specific Types

#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace softphysics::renderengine
{
    /// Linear red, green, blue, and alpha color components.
    struct LinearColor
    {
        /// Red channel in linear color space.
        float r;
        /// Green channel in linear color space.
        float g;
        /// Blue channel in linear color space.
        float b;
        /// Alpha channel, where zero is transparent and one is opaque.
        float a;
    };

    /// One CPU-side mesh vertex with model-space position, normal, and color.
    struct MeshVertex
    {
        std::array<float, 3> position{};
        std::array<float, 3> normal{0.0f, 0.0f, 1.0f};
        LinearColor color{1.0f, 1.0f, 1.0f, 1.0f};
    };

    /// CPU-side triangle mesh passed to a renderer adapter.
    struct MeshData
    {
        /// Vertex attributes in model space.
        std::vector<MeshVertex> vertices;
        /// Optional triangle-list indices; an empty list means draw vertices in order.
        std::vector<std::uint32_t> indices;
    };

    /// Opaque renderer-owned identifier for an uploaded mesh.
    struct MeshHandle
    {
        std::uint32_t id = 0;

        /// @return True when this handle refers to a renderer-owned mesh.
        [[nodiscard]] explicit operator bool() const noexcept { return id != 0; }
    };

    /// Three-dimensional vector used by renderer-facing types.
    struct Vector3
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    /// Position, Euler rotation, and scale applied to a rendered mesh.
    struct Transform3D
    {
        /// World-space translation.
        Vector3 position{};
        /// Euler angles in radians, applied X then Y then Z.
        Vector3 rotationRadians{};
        /// Per-axis scale, with one meaning unchanged size.
        Vector3 scale{1.0f, 1.0f, 1.0f};
    };

    /// View and perspective settings for a 3D scene.
    struct Camera3D
    {
        /// Engine coordinates are left-handed: +Y is up and +Z is forward.
        /// Camera position in world space.
        Vector3 position{0.0f, 0.0f, -3.5f};
        /// World-space point the camera looks toward.
        Vector3 target{};
        /// Direction treated as vertical by the view transform.
        Vector3 up{0.0f, 1.0f, 0.0f};
        /// Vertical field of view in radians.
        float verticalFovRadians = 1.04719755f;
        /// Near clipping distance in world units.
        float nearPlane = 0.1f;
        /// Far clipping distance in world units.
        float farPlane = 100.0f;
    };
};
