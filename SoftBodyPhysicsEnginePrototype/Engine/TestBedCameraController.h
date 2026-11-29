#pragma once

#include <array>
#include <cstddef>

#include "../RenderEngine/RenderTypes.h"
#include "../Window/WindowTypes.h"

namespace softphysics::engine::testbed
{
    // Testbed-only camera controls; game camera input will be supplied by a game layer.
    class CameraController final
    {
    public:
        void initialize(const renderengine::Camera3D& camera);
        void set_key(window::KeyCode key, bool isDown) noexcept;
        void clear_keys() noexcept;
        [[nodiscard]] bool update(renderengine::Camera3D& camera, float deltaSeconds);

    private:
        static constexpr std::size_t KeyCount = static_cast<std::size_t>(window::KeyCode::Count);
        std::array<bool, KeyCount> keysDown_{};
        float yaw_ = 0.0f;
        float pitch_ = 0.0f;
        float focusDistance_ = 1.0f;
    };
}
