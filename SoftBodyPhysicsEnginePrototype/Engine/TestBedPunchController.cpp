#include "TestBedPunchController.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <random>

namespace softphysics::engine::testbed
{
    namespace
    {
        constexpr float GloveRadiusMeters = 0.075f;
        constexpr float GloveStartZ = 0.72f;
        constexpr float MaximumRandomImpactForceNewtons = 1.0f;
        constexpr float PunchCycleSeconds = 2.8f;
        constexpr float PunchApproachSeconds = 0.75f;
        constexpr float PunchHoldSeconds = 0.18f;
        constexpr float PunchReleaseSeconds = 0.42f;
        constexpr float PunchAttackEndSeconds =
            PunchApproachSeconds + PunchHoldSeconds + PunchReleaseSeconds;
        constexpr float FixedStepSeconds = 1.0f / 120.0f;
        constexpr std::uint32_t MaximumSubstepsPerFrame = 16;

        using physics::Vector3;

        Vector3 add(Vector3 a, Vector3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
        Vector3 subtract(Vector3 a, Vector3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
        Vector3 scale(Vector3 value, float amount)
        {
            return {value.x * amount, value.y * amount, value.z * amount};
        }
        float dot(Vector3 a, Vector3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

        bool normalize(Vector3& value)
        {
            const float lengthSquared = dot(value, value);
            if (!std::isfinite(lengthSquared) || lengthSquared < 1.0e-12f) return false;
            value = scale(value, 1.0f / std::sqrt(lengthSquared));
            return true;
        }

        float smooth_step(float edge0, float edge1, float value)
        {
            const float t = std::clamp((value - edge0) / (edge1 - edge0), 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        }

        Vector3 punch_position_at(
            const auto& current,
            const auto& next,
            float simulationTime)
        {
            const float phase = std::fmod(simulationTime, PunchCycleSeconds);
            float progress = 0.0f;
            if (phase < PunchApproachSeconds)
            {
                progress = smooth_step(0.0f, 1.0f, phase / PunchApproachSeconds);
            }
            else if (phase < PunchApproachSeconds + PunchHoldSeconds)
            {
                progress = 1.0f;
            }
            else if (phase < PunchAttackEndSeconds)
            {
                const float release = (phase - PunchApproachSeconds - PunchHoldSeconds) /
                                      PunchReleaseSeconds;
                progress = 1.0f - smooth_step(0.0f, 1.0f, release);
            }
            else
            {
                // Blend between staging points during the idle gap to avoid teleporting.
                const float idleProgress = smooth_step(
                    0.0f, 1.0f,
                    (phase - PunchAttackEndSeconds) /
                        (PunchCycleSeconds - PunchAttackEndSeconds));
                return add(current.start, scale(subtract(next.start, current.start), idleProgress));
            }

            const float remaining = 1.0f - progress;
            Vector3 position = add(
                add(scale(current.start, remaining * remaining),
                    scale(current.control, 2.0f * remaining * progress)),
                scale(current.target, progress * progress));
            if (current.arcMeters > 0.0f)
            {
                constexpr float Pi = 3.14159265f;
                position = add(position, scale(current.arcDirection,
                    current.arcMeters * std::sin(Pi * progress)));
            }
            return position;
        }
    }

    void PunchController::initialize(
        const physics::Aabb& torsoBounds,
        bool randomized,
        float targetHeightFraction,
        float contactInsetMeters)
    {
        // Use fresh system entropy per run so the randomized sequence changes on launch.
        std::random_device entropySource;
        std::seed_seq seed{entropySource(), entropySource(), entropySource(), entropySource(),
                           entropySource(), entropySource(), entropySource(), entropySource()};
        random_.seed(seed);
        randomized_ = randomized;
        torsoBounds_ = torsoBounds;
        targetHeightFraction_ = std::clamp(targetHeightFraction, 0.0f, 1.0f);
        contactInsetMeters_ = std::clamp(contactInsetMeters, 0.0f, GloveRadiusMeters);
        simulationAccumulator_ = 0.0f;
        simulationTime_ = 0.0f;
        activePunchCycle_ = 0;
        gloveWasInContact_ = false;
        activePunch_ = make_profile(torsoBounds);
        nextPunch_ = make_profile(torsoBounds);
        previousGlovePosition_ = punch_position_at(activePunch_, nextPunch_, 0.0f);
        std::cout << "Punch mode: " << (randomized_ ? "randomized" : "fixed straight")
                  << " (press R to toggle).\n";
        std::cout << "Punch profile: " << activePunch_.name
                  << " (impact force setting " << activePunch_.impactForceNewtons << " N).\n";
    }

    PunchController::PunchProfile PunchController::make_profile(const physics::Aabb& bounds)
    {
        if (!randomized_)
        {
            const float centerX = (bounds.minimum.x + bounds.maximum.x) * 0.5f;
            const float centerY = bounds.minimum.y +
                (bounds.maximum.y - bounds.minimum.y) * targetHeightFraction_;
            const Vector3 start{centerX, centerY, bounds.maximum.z + GloveStartZ};
            const Vector3 target{centerX, centerY,
                                 bounds.maximum.z + GloveRadiusMeters - contactInsetMeters_};
            return {start, scale(add(start, target), 0.5f), target};
        }

        std::uniform_real_distribution<float> unit(-1.0f, 1.0f);
        std::uniform_real_distribution<float> force(0.0f, MaximumRandomImpactForceNewtons);
        std::uniform_int_distribution<int> kind(0, 4);
        const float width = bounds.maximum.x - bounds.minimum.x;
        const float height = bounds.maximum.y - bounds.minimum.y;
        const float centerX = (bounds.minimum.x + bounds.maximum.x) * 0.5f;
        const float centerY = bounds.minimum.y +
            (bounds.maximum.y - bounds.minimum.y) * targetHeightFraction_;
        const Vector3 surfacePoint{
            centerX + unit(random_) * width * 0.12f,
            centerY + unit(random_) * height * 0.12f,
            bounds.maximum.z};
        Vector3 normal{};
        Vector3 arcDirection{};
        float arcMeters = 0.0f;
        const int kindValue = kind(random_);
        const char* name = "Straight";
        if (kindValue == 0)
        {
            normal = {unit(random_) * 0.35f, unit(random_) * 0.2f, 1.0f};
        }
        else if (kindValue == 1 || kindValue == 2)
        {
            const float side = kindValue == 1 ? -1.0f : 1.0f;
            name = kindValue == 1 ? "Left hook" : "Right hook";
            normal = {side, unit(random_) * 0.15f, 0.35f + (unit(random_) + 1.0f) * 0.2f};
            arcMeters = 0.075f;
        }
        else if (kindValue == 3)
        {
            name = "Uppercut";
            normal = {unit(random_) * 0.12f, -1.0f, 0.35f + (unit(random_) + 1.0f) * 0.2f};
        }
        else
        {
            name = "Overhand";
            normal = {unit(random_) * 0.2f, 0.75f, 0.65f};
        }
        if (!normalize(normal)) normal = {0.0f, 0.0f, 1.0f};
        if (arcMeters > 0.0f)
        {
            arcDirection = {-normal.z, 0.0f, normal.x};
            if (!normalize(arcDirection)) arcDirection = {1.0f, 0.0f, 0.0f};
        }
        const Vector3 target = add(
            surfacePoint, scale(normal, GloveRadiusMeters - contactInsetMeters_));
        const Vector3 start{centerX, centerY, bounds.maximum.z + GloveStartZ};
        const Vector3 control = add(target, scale(normal, 0.32f));
        const float forceNewtons = force(random_);
        return {start, control, target, normal, arcDirection, arcMeters, name,
                forceNewtons / MaximumRandomImpactForceNewtons, forceNewtons};
    }

    void PunchController::reset(physics::XpbdSoftBody& torso)
    {
        torso.reset();
        simulationTime_ = 0.0f;
        simulationAccumulator_ = 0.0f;
        activePunchCycle_ = 0;
        gloveWasInContact_ = false;
        activePunch_ = make_profile(torsoBounds_);
        nextPunch_ = make_profile(torsoBounds_);
        previousGlovePosition_ = punch_position_at(activePunch_, nextPunch_, 0.0f);
        std::cout << "Torso and punch cycle reset.\n";
    }

    void PunchController::toggle_randomized()
    {
        randomized_ = !randomized_;
        std::cout << "Random punch profiles " << (randomized_ ? "enabled" : "disabled")
                  << "; the queued profile plays before the mode change takes effect.\n";
    }

    void PunchController::advance(
        float frameDeltaSeconds,
        physics::XpbdSoftBody& torso,
        physics::Vector3 gravityAcceleration)
    {
        simulationAccumulator_ += frameDeltaSeconds;
        std::uint32_t substeps = 0;
        while (simulationAccumulator_ >= FixedStepSeconds && substeps < MaximumSubstepsPerFrame)
        {
            const float nextTime = simulationTime_ + FixedStepSeconds;
            const auto nextCycle = static_cast<std::uint64_t>(nextTime / PunchCycleSeconds);
            if (nextCycle != activePunchCycle_)
            {
                activePunch_ = nextPunch_;
                activePunchCycle_ = nextCycle;
                nextPunch_ = make_profile(torsoBounds_);
                gloveWasInContact_ = false;
                std::cout << "Punch profile: " << activePunch_.name
                          << " (impact force setting " << activePunch_.impactForceNewtons << " N).\n";
            }

            const Vector3 glovePosition = punch_position_at(activePunch_, nextPunch_, nextTime);
            const Vector3 gloveVelocity = scale(subtract(glovePosition, previousGlovePosition_),
                                                1.0f / FixedStepSeconds);
            auto contact = torso.collide_sphere({glovePosition, GloveRadiusMeters}, gloveVelocity);
            if (contact)
            {
                const float closingSpeed = std::max(0.0f, -dot(gloveVelocity, contact->normal));
                if (!gloveWasInContact_)
                {
                    constexpr float gloveMassKg = 3.0f;
                    constexpr float torsoMassKg = 18.0f;
                    constexpr float restitution = 0.12f;
                    constexpr float frictionCoefficient = 0.55f;
                    constexpr float maximumPunchImpulseNs = 2.5f;
                    const float effectiveMass = (gloveMassKg * torsoMassKg) /
                                                (gloveMassKg + torsoMassKg);
                    contact->normalImpulse = std::min(
                        effectiveMass * (1.0f + restitution) * closingSpeed,
                        maximumPunchImpulseNs) * activePunch_.impactStrength;
                    const float normalVelocity = dot(gloveVelocity, contact->normal);
                    const Vector3 tangentVelocity = subtract(
                        gloveVelocity, scale(contact->normal, normalVelocity));
                    Vector3 tangentImpulse = scale(tangentVelocity,
                                                   effectiveMass * activePunch_.impactStrength);
                    const float tangentLength = std::sqrt(dot(tangentImpulse, tangentImpulse));
                    const float maximumTangentImpulse = frictionCoefficient * contact->normalImpulse;
                    if (tangentLength > maximumTangentImpulse && tangentLength > 1.0e-8f)
                    {
                        tangentImpulse = scale(tangentImpulse, maximumTangentImpulse / tangentLength);
                    }
                    contact->tangentialImpulse = tangentImpulse;
                }
                contact->maximumContactForceNewtons = activePunch_.impactForceNewtons;
                torso.add_contact(*contact);
                gloveWasInContact_ = true;
            }
            else
            {
                gloveWasInContact_ = false;
            }

            torso.step(FixedStepSeconds, gravityAcceleration);
            previousGlovePosition_ = glovePosition;
            simulationTime_ = nextTime;
            simulationAccumulator_ -= FixedStepSeconds;
            ++substeps;
        }
        // Drop excess backlog after a long stall rather than spiraling indefinitely.
        if (simulationAccumulator_ >= FixedStepSeconds)
        {
            simulationAccumulator_ = std::fmod(simulationAccumulator_, FixedStepSeconds);
        }
    }

    physics::Vector3 PunchController::glove_position_for_render() const
    {
        return punch_position_at(activePunch_, nextPunch_, simulationTime_ + simulationAccumulator_);
    }
}
