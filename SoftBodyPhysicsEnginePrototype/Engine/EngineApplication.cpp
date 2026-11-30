#include <softphysics/EngineApplication.h>

#include "../RenderEngine/IRenderEngine.h"
#include "../Window/SdlWindowSystem/SdlWindowSystem.h"
#include "TestBedCameraController.h"
#include "TestBedPunchController.h"
#include "SoftBodyImpactScene.h"

#if defined(SOFTPHYSICS_HAS_D3D12_RENDERER)
#include "../RenderEngine/Adapters/Windows/D3D12/D3D12RenderEngine.h"
#endif

#include <chrono>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <thread>
#include <variant>

namespace softphysics::engine
{
    using softphysics::window::KeyCode;

    struct EngineApplication::Impl
    {
        std::unique_ptr<softphysics::window::SdlWindowSystem> windowSystem;
        std::unique_ptr<softphysics::renderengine::IRenderEngine> renderer;
        std::optional<softphysics::window::WindowHandle> window;
        softphysics::engine::testbed::SoftBodyImpactScene impactScene;
        softphysics::physics::Vector3 gravityAcceleration{0.0f, -9.81f, 0.0f};
        softphysics::renderengine::Camera3D camera;
        softphysics::engine::testbed::CameraController cameraController;
        softphysics::engine::testbed::PunchController punchController;
        bool showMaterialDebug = false;
        bool initialized = false;
        bool running = false;
    };

    EngineApplication::EngineApplication()
        : impl_(std::make_unique<Impl>())
    {
    }

    EngineApplication::~EngineApplication()
    {
        shutdown();
    }

    bool EngineApplication::initialize(const EngineConfig& config)
    {
        if (impl_->initialized)
        {
            return false;
        }
        if (!std::isfinite(config.gravity.x) || !std::isfinite(config.gravity.y) ||
            !std::isfinite(config.gravity.z))
        {
            std::cerr << "World gravity must contain finite acceleration values.\n";
            return false;
        }
        impl_->gravityAcceleration = {
            config.gravity.x, config.gravity.y, config.gravity.z};

        // Platform objects are owned behind interfaces; this prototype currently selects SDL + D3D12.
        impl_->windowSystem = std::make_unique<softphysics::window::SdlWindowSystem>();

        softphysics::window::WindowDesc windowDesc;
        windowDesc.title = config.windowTitle != nullptr ? config.windowTitle : "Soft Physics Engine";
        windowDesc.size = {config.windowWidth, config.windowHeight};
        windowDesc.resizable = config.resizable;
        windowDesc.high_dpi = config.highDpi;

        impl_->window = impl_->windowSystem->create_window(windowDesc);
        if (!impl_->window)
        {
            std::cerr << "Could not create the application window.\n";
            shutdown();
            return false;
        }

        const auto drawableSize = impl_->windowSystem->get_drawable_size(*impl_->window);
        std::cout << "Window created at "
                  << drawableSize.width << " x " << drawableSize.height
                  << " drawable pixels. Close the window to exit.\n";

#if defined(SOFTPHYSICS_HAS_D3D12_RENDERER)
        impl_->renderer = std::make_unique<softphysics::renderengine::windows::d3d12::D3D12RenderEngine>(
            *impl_->windowSystem);
        if (!impl_->renderer->initialize(*impl_->window, drawableSize))
        {
            std::cerr << "Could not initialize the Direct3D 12 renderer.\n";
            shutdown();
            return false;
        }

        // Resolve testbed assets beside the executable; scene setup owns mesh and physics import.
        const char* executableDirectory = SDL_GetBasePath();
        if (executableDirectory == nullptr)
        {
            std::cerr << "Could not locate the testbed executable directory: "
                      << SDL_GetError() << "\n";
            shutdown();
            return false;
        }
        const std::filesystem::path assetDirectory =
            std::filesystem::u8path(executableDirectory) /
            std::filesystem::u8path(config.assetDirectory != nullptr ? config.assetDirectory : "assets");
        if (!impl_->impactScene.initialize(*impl_->renderer, assetDirectory))
        {
            shutdown();
            return false;
        }
        const auto bounds = impl_->impactScene.surface_bounds();
        const float centerX = (bounds.minimum.x + bounds.maximum.x) * 0.5f;
        const float centerY = (bounds.minimum.y + bounds.maximum.y) * 0.5f;
        const float centerZ = (bounds.minimum.z + bounds.maximum.z) * 0.5f;
        const float modelWidth = bounds.maximum.x - bounds.minimum.x;
        const float modelHeight = bounds.maximum.y - bounds.minimum.y;
        constexpr float VerticalFovRadians = 1.04719755f;
        const float verticalFit = modelHeight * 0.5f /
                                  std::tan(VerticalFovRadians * 0.5f);
        const float horizontalFit = modelWidth * 0.5f /
                                    (std::tan(VerticalFovRadians * 0.5f) *
                                     static_cast<float>(drawableSize.width) /
                                     static_cast<float>(drawableSize.height));
        const float cameraDistance = std::max(verticalFit, horizontalFit) * 1.25f;
        impl_->camera = {};
        impl_->camera.target = {centerX, centerY, centerZ};
        impl_->camera.position = {centerX, centerY + modelHeight * 0.08f,
                                  centerZ + cameraDistance};
        impl_->camera.verticalFovRadians = VerticalFovRadians;
        impl_->camera.nearPlane = std::max(0.01f, cameraDistance * 0.01f);
        impl_->camera.farPlane = std::max(100.0f, cameraDistance + modelHeight * 2.0f);
        impl_->cameraController.initialize(impl_->camera);
        if (!impl_->renderer->set_camera(impl_->camera))
        {
            std::cerr << "Could not set up the test camera for the imported model.\n";
            shutdown();
            return false;
        }
        impl_->punchController.initialize(
            impl_->impactScene.glove_target_bounds(), config.randomizePunches,
            impl_->impactScene.punch_target_height_fraction(),
            impl_->impactScene.punch_contact_inset_meters());
#endif

        impl_->initialized = true;
        return true;
    }

    int EngineApplication::run()
    {
        if (!impl_->initialized)
        {
            std::cerr << "EngineApplication must be initialized before run().\n";
            return 1;
        }

        impl_->running = true;
        int exitCode = 0;
        auto previousCameraUpdate = std::chrono::steady_clock::now();
        auto previousFrameUpdate = previousCameraUpdate;
        while (impl_->running)
        {
            softphysics::window::WindowEvent event;
            while (impl_->windowSystem->poll_event(event))
            {
                if (std::holds_alternative<softphysics::window::ApplicationQuitRequested>(event))
                {
                    impl_->running = false;
                }
                else if (const auto* close =
                             std::get_if<softphysics::window::WindowCloseRequested>(&event))
                {
                    if (close->window.id == impl_->window->id)
                    {
                        impl_->running = false;
                    }
                }
                else if (const auto* resized =
                             std::get_if<softphysics::window::WindowResized>(&event))
                {
                    if (resized->window.id == impl_->window->id)
                    {
                        std::cout << "Drawable size changed to "
                                  << resized->drawable_size.width << " x "
                                  << resized->drawable_size.height << " pixels.\n";
                        if (impl_->renderer && !impl_->renderer->resize(resized->drawable_size))
                        {
                            std::cerr << "Could not resize the renderer.\n";
                            impl_->running = false;
                            exitCode = 1;
                        }
                    }
                }
                else if (const auto* key = std::get_if<softphysics::window::KeyChanged>(&event))
                {
                    if (key->window.id == impl_->window->id && key->key == KeyCode::T &&
                        key->is_down && !key->repeat)
                    {
                        impl_->punchController.reset(impl_->impactScene.torso());
                    }
                    else if (key->window.id == impl_->window->id && key->key == KeyCode::R &&
                        key->is_down && !key->repeat)
                    {
                        impl_->punchController.toggle_randomized();
                    }
                    else if (key->window.id == impl_->window->id && key->key == KeyCode::M &&
                        key->is_down && !key->repeat)
                    {
                        impl_->showMaterialDebug = !impl_->showMaterialDebug;
                        std::cout << "Material debug colors "
                                  << (impl_->showMaterialDebug ? "enabled" : "disabled")
                                  << ".\n";
                    }
                    else if (key->window.id == impl_->window->id && key->key != KeyCode::Count)
                    {
                        impl_->cameraController.set_key(key->key, key->is_down);
                    }
                }
                else if (const auto* focusLost =
                             std::get_if<softphysics::window::WindowFocusLost>(&event))
                {
                    if (focusLost->window.id == impl_->window->id)
                    {
                        impl_->cameraController.clear_keys();
                    }
                }
            }

            if (!impl_->running)
            {
                break;
            }

            if (impl_->renderer)
            {
                const auto cameraUpdateTime = std::chrono::steady_clock::now();
                const float frameDeltaSeconds = std::clamp(
                    std::chrono::duration<float>(cameraUpdateTime - previousFrameUpdate).count(),
                    0.0f,
                    0.25f);
                previousFrameUpdate = cameraUpdateTime;
                const float cameraDeltaSeconds = std::clamp(
                    std::chrono::duration<float>(cameraUpdateTime - previousCameraUpdate).count(),
                    0.0f,
                    0.1f);
                previousCameraUpdate = cameraUpdateTime;
                if (impl_->cameraController.update(impl_->camera, cameraDeltaSeconds) &&
                    !impl_->renderer->set_camera(impl_->camera))
                {
                    std::cerr << "Could not update the camera from keyboard input.\n";
                    impl_->running = false;
                    exitCode = 1;
                    continue;
                }

                impl_->punchController.advance(
                    frameDeltaSeconds,
                    impl_->impactScene.torso(),
                    impl_->gravityAcceleration);

                if (!impl_->renderer->begin_frame())
                {
                    std::cerr << "Could not begin a renderer frame.\n";
                    impl_->running = false;
                    exitCode = 1;
                    continue;
                }

                impl_->renderer->clear({0.25f, 0.65f, 0.95f, 1.0f});
                if (!impl_->impactScene.draw(
                        *impl_->renderer,
                        impl_->punchController.glove_position_for_render(),
                        impl_->showMaterialDebug))
                {
                    impl_->running = false;
                    exitCode = 1;
                    continue;
                }
                if (!impl_->renderer->present())
                {
                    std::cerr << "Could not present a renderer frame.\n";
                    impl_->running = false;
                    exitCode = 1;
                }
            }
            else
            {
                // Other platform renderer adapters will replace this idle wait.
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }

        return exitCode;
    }

    void EngineApplication::shutdown()
    {
        if (!impl_)
        {
            return;
        }

        impl_->running = false;
        if (impl_->renderer)
        {
            impl_->impactScene.shutdown(*impl_->renderer);
            impl_->renderer->shutdown();
            impl_->renderer.reset();
        }

        if (impl_->windowSystem && impl_->window)
        {
            impl_->windowSystem->destroy_window(*impl_->window);
        }
        impl_->window.reset();
        impl_->windowSystem.reset();
        impl_->initialized = false;
    }
}
