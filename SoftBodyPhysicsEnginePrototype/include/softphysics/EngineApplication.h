#pragma once

#include <cstdint>
#include <memory>

#include "EngineExport.h"

namespace softphysics::engine
{
    /// World gravity acceleration in meters per second squared.
    struct GravityAcceleration
    {
        /// Acceleration along the engine's +X axis, in meters per second squared.
        float x = 0.0f;
        /// Acceleration along the engine's +Y axis, in meters per second squared.
        float y = -9.81f;
        /// Acceleration along the engine's +Z axis, in meters per second squared.
        float z = 0.0f;
    };

    /// Startup settings accepted by EngineApplication.
    struct EngineConfig
    {
        /// Title displayed by the testbed window.
        const char* windowTitle = "Soft Physics Engine Test Bed";
        /// Asset directory relative to the executable directory.
        const char* assetDirectory = "assets";
        /// Requested client width in logical pixels.
        std::uint32_t windowWidth = 1280;
        /// Requested client height in logical pixels.
        std::uint32_t windowHeight = 720;
        /// Whether the user can resize the testbed window.
        bool resizable = true;
        /// Requests high-density display support from the window system.
        bool highDpi = true;
        /// Starts the testbed with randomized punch profiles; R toggles the mode.
        bool randomizePunches = false;
        /// World gravity applied to simulated soft bodies; the scripted glove is kinematic.
        GravityAcceleration gravity{};
    };

    /// Public DLL entry point for initializing, running, and stopping the current testbed.
    /// The application currently creates the built-in impact scene during initialization.
    class SOFTPHYSICS_ENGINE_API EngineApplication final
    {
    public:
        /// Creates an uninitialized application instance.
        EngineApplication();
        /// Shuts down any initialized systems before destroying the instance.
        ~EngineApplication();

        EngineApplication(const EngineApplication&) = delete;
        EngineApplication& operator=(const EngineApplication&) = delete;

        /// Initializes the window, renderer, and built-in testbed scene.
        /// @param config Window, asset, gravity, and startup punch settings.
        /// @return True when all required systems and the testbed scene initialize successfully.
        bool initialize(const EngineConfig& config = {});
        /// Runs the application event and rendering loop.
        /// @return Zero after a normal exit, or a nonzero error code after a runtime failure.
        int run();
        /// Releases scene, renderer, and window resources.
        void shutdown();

    private:
        struct Impl;
        std::unique_ptr<Impl> impl_;
    };
}
