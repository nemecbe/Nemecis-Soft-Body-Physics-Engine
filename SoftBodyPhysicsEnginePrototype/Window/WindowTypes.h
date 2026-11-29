// Portable window descriptions, handles, and events.

#pragma once

#include <cstdint>
#include <string>
#include <variant>

#include "../Core/Types/Types.h"


namespace softphysics::window
{
    using softphysics::core::Extent2D;

    /// Requested window properties in logical pixels.
    struct WindowDesc
    {
        /// Text shown in the title bar.
        std::string title;
        /// Requested client-area size in logical pixels.
        Extent2D size{1280, 720};
        /// Enables user resizing when supported by the platform.
        bool resizable = true;
        /// Requests a high-density drawable when supported by the platform.
        bool high_dpi = true;
    };

    /// Engine-owned identifier for a window; it is independent of native IDs.
    struct WindowHandle
    {
        /// Stable engine-assigned identifier; zero is the invalid value.
        std::uint64_t id = 0;
    };

    /// Notifies the application that a particular window should close.
    struct WindowCloseRequested
    {
        /// Window the user requested to close.
        WindowHandle window{};
    };

    /// Reports logical and drawable dimensions after a window resize.
    struct WindowResized
    {
        /// Window whose dimensions changed.
        WindowHandle window{};
        /// Client-area size in logical pixels.
        Extent2D logical_size{};
        /// Renderable size in physical drawable pixels.
        Extent2D drawable_size{};
    };

    /// Keyboard keys normalized across window-system implementations.
    enum class KeyCode : std::uint8_t
    {
        W,
        A,
        S,
        D,
        ArrowUp,
        ArrowDown,
        ArrowLeft,
        ArrowRight,
        R,
        T,
        M,
        /// Sentinel value marking the number of supported keys.
        Count
    };

    /// Reports a key press or release; repeat is true for a repeated key-down event.
    struct KeyChanged
    {
        /// Window that received the key event.
        WindowHandle window{};
        /// Normalized key identifier.
        KeyCode key = KeyCode::W;
        /// True for key-down and false for key-up.
        bool is_down = false;
        /// True when this key-down repeats because it is held.
        bool repeat = false;
    };

    /// Reports that a window lost keyboard focus.
    struct WindowFocusLost
    {
        /// Window that lost focus.
        WindowHandle window{};
    };

    /// Reports a platform-level request to quit the application.
    struct ApplicationQuitRequested
    {
    };

    /// Events returned by IWindowSystem::poll_event.
    using WindowEvent = std::variant<
        WindowCloseRequested,
        WindowResized,
        KeyChanged,
        WindowFocusLost,
        ApplicationQuitRequested
    >;
};
