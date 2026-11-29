#pragma once

#include <cstdint>
#include <random>

#include "../Physics/XpbdSoftBody.h"

namespace softphysics::engine::testbed
{
    // Owns the testbed's scripted glove motion and impact-force calculation.
    class PunchController final
    {
    public:
        void initialize(const physics::Aabb& torsoBounds, bool randomized);
        void reset(physics::XpbdSoftBody& torso);
        void toggle_randomized();
        void advance(
            float frameDeltaSeconds,
            physics::XpbdSoftBody& torso,
            physics::Vector3 gravityAcceleration);
        [[nodiscard]] physics::Vector3 glove_position_for_render() const;

    private:
        struct PunchProfile
        {
            physics::Vector3 start{};
            physics::Vector3 control{};
            physics::Vector3 target{};
            physics::Vector3 approachNormal{0.0f, 0.0f, 1.0f};
            physics::Vector3 arcDirection{};
            float arcMeters = 0.0f;
            const char* name = "Fixed straight punch";
            float impactStrength = 1.0f;
            float impactForceNewtons = 12.0f;
        };

        [[nodiscard]] PunchProfile make_profile(const physics::Aabb& torsoBounds);

        std::mt19937 random_{};
        PunchProfile activePunch_{};
        PunchProfile nextPunch_{};
        physics::Vector3 previousGlovePosition_{};
        float simulationAccumulator_ = 0.0f;
        float simulationTime_ = 0.0f;
        std::uint64_t activePunchCycle_ = 0;
        bool randomized_ = false;
        bool gloveWasInContact_ = false;
    };
}
