#include "TestBedCameraController.h"

#include <algorithm>
#include <cmath>

namespace softphysics::engine::testbed
{
    namespace
    {
        renderengine::Vector3 camera_forward(float yaw, float pitch)
        {
            const float horizontal = std::cos(pitch);
            return {std::sin(yaw) * horizontal, std::sin(pitch), std::cos(yaw) * horizontal};
        }
    }

    void CameraController::initialize(const renderengine::Camera3D& camera)
    {
        renderengine::Vector3 direction{
            camera.target.x - camera.position.x,
            camera.target.y - camera.position.y,
            camera.target.z - camera.position.z};
        const float lengthSquared = direction.x * direction.x + direction.y * direction.y +
                                   direction.z * direction.z;
        focusDistance_ = std::sqrt(lengthSquared);
        if (std::isfinite(lengthSquared) && lengthSquared > 1.0e-12f)
        {
            const float inverseLength = 1.0f / focusDistance_;
            direction.x *= inverseLength;
            direction.y *= inverseLength;
            direction.z *= inverseLength;
            yaw_ = std::atan2(direction.x, direction.z);
            pitch_ = std::asin(std::clamp(direction.y, -1.0f, 1.0f));
        }
        else
        {
            focusDistance_ = 1.0f;
        }
        keysDown_.fill(false);
    }

    void CameraController::set_key(window::KeyCode key, bool isDown) noexcept
    {
        const auto index = static_cast<std::size_t>(key);
        if (index < keysDown_.size()) keysDown_[index] = isDown;
    }

    void CameraController::clear_keys() noexcept
    {
        keysDown_.fill(false);
    }

    bool CameraController::update(renderengine::Camera3D& camera, float deltaSeconds)
    {
        // WASD moves relative to the view; arrow keys rotate around the target point.
        const auto down = [this](window::KeyCode key)
        {
            return keysDown_[static_cast<std::size_t>(key)];
        };
        const float yawInput = static_cast<float>(down(window::KeyCode::ArrowRight)) -
                               static_cast<float>(down(window::KeyCode::ArrowLeft));
        const float pitchInput = static_cast<float>(down(window::KeyCode::ArrowUp)) -
                                 static_cast<float>(down(window::KeyCode::ArrowDown));
        constexpr float turnSpeed = 1.5f;
        constexpr float moveSpeed = 0.8f;
        yaw_ += yawInput * turnSpeed * deltaSeconds;
        pitch_ = std::clamp(pitch_ + pitchInput * turnSpeed * deltaSeconds, -1.45f, 1.45f);

        const float forwardInput = static_cast<float>(down(window::KeyCode::W)) -
                                   static_cast<float>(down(window::KeyCode::S));
        const float strafeInput = static_cast<float>(down(window::KeyCode::D)) -
                                  static_cast<float>(down(window::KeyCode::A));
        const auto forward = camera_forward(yaw_, pitch_);
        const renderengine::Vector3 right{std::cos(yaw_), 0.0f, -std::sin(yaw_)};
        renderengine::Vector3 movement{
            forward.x * forwardInput + right.x * strafeInput,
            forward.y * forwardInput,
            forward.z * forwardInput + right.z * strafeInput};

        const bool hasRotationInput = yawInput != 0.0f || pitchInput != 0.0f;
        const bool hasMovementInput = forwardInput != 0.0f || strafeInput != 0.0f;
        if (!hasRotationInput && !hasMovementInput) return false;

        const float movementLengthSquared = movement.x * movement.x +
                                            movement.y * movement.y +
                                            movement.z * movement.z;
        if (hasMovementInput && std::isfinite(movementLengthSquared) &&
            movementLengthSquared > 1.0e-12f)
        {
            const float inverseLength = 1.0f / std::sqrt(movementLengthSquared);
            movement.x *= inverseLength;
            movement.y *= inverseLength;
            movement.z *= inverseLength;
            camera.position.x += movement.x * moveSpeed * deltaSeconds;
            camera.position.y += movement.y * moveSpeed * deltaSeconds;
            camera.position.z += movement.z * moveSpeed * deltaSeconds;
        }
        const auto newForward = camera_forward(yaw_, pitch_);
        camera.target = {
            camera.position.x + newForward.x * focusDistance_,
            camera.position.y + newForward.y * focusDistance_,
            camera.position.z + newForward.z * focusDistance_};
        return true;
    }
}
