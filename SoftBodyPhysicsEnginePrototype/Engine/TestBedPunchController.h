#pragma once

#include <cstdint>
#include <random>

#include "../Physics/XpbdSoftBody.h"

namespace softphysics::engine::testbed
{
    /// Owns scripted punch profiles, glove motion, and impact-force calculation.
    class PunchController final
    {
    public:
        /// Seeds the profile sequence and creates the initial active and queued punches.
        /// @param torsoBounds Current body bounds used to aim punch profiles.
        /// @param randomized Whether to start with randomized punch profiles.
        void initialize(
            const physics::Aabb& torsoBounds,
            bool randomized,
            float targetHeightFraction = 0.5f,
            float contactInsetMeters = 0.008f);
        /// Resets the torso and restarts the punch cycle using the current mode.
        /// @param torso Soft-body simulation to reset.
        void reset(physics::XpbdSoftBody& torso);
        /// Toggles random profile generation for future queued punches.
        void toggle_randomized();
        /// Advances fixed-step contact simulation for the elapsed render-frame time.
        /// @param frameDeltaSeconds Elapsed render-frame duration in seconds.
        /// @param torso Soft-body simulation receiving collision and impact response.
        /// @param gravityAcceleration World gravity applied during each fixed step.
        void advance(
            float frameDeltaSeconds,
            physics::XpbdSoftBody& torso,
            physics::Vector3 gravityAcceleration);
        /// Returns the interpolated glove position for rendering between physics steps.
        /// @return World-space glove position interpolated to the current render time.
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
        physics::Aabb torsoBounds_{};
        float targetHeightFraction_ = 0.5f;
        float contactInsetMeters_ = 0.008f;
        float simulationAccumulator_ = 0.0f;
        float simulationTime_ = 0.0f;
        std::uint64_t activePunchCycle_ = 0;
        bool randomized_ = false;
        bool gloveWasInContact_ = false;
    };
}
