#pragma once

#include <array>
#include <cstddef>

#include "../RenderEngine/RenderTypes.h"
#include "../Window/WindowTypes.h"

namespace softphysics::engine::testbed
{
    /// Testbed-only keyboard controller for orbit-style camera movement.
    class CameraController final
    {
    public:
        /// Initializes the controller's angles and focus distance from a camera.
        /// @param camera Initial view position and target.
        void initialize(const renderengine::Camera3D& camera);
        /// Updates the held state of a normalized window-system key.
        /// @param key Normalized key identifier.
        /// @param isDown True while the key is held, false after release.
        void set_key(window::KeyCode key, bool isDown) noexcept;
        /// Clears held keys, for example after the window loses focus.
        void clear_keys() noexcept;
        /// Applies held movement/rotation keys and returns whether the camera changed.
        /// @param camera Camera state to update.
        /// @param deltaSeconds Time elapsed since the previous camera update.
        /// @return True if movement or rotation changed the camera.
        [[nodiscard]] bool update(renderengine::Camera3D& camera, float deltaSeconds);

    private:
        static constexpr std::size_t KeyCount = static_cast<std::size_t>(window::KeyCode::Count);
        std::array<bool, KeyCount> keysDown_{};
        float yaw_ = 0.0f;
        float pitch_ = 0.0f;
        float focusDistance_ = 1.0f;
    };
}
