// Window-system adapter contract used by the application.

#pragma once

#include <optional>

#include "../Core/Types/Types.h"
#include "WindowTypes.h"

namespace softphysics::window
{
    /// Creates windows and translates native events into portable WindowEvent values.
	class IWindowSystem {
	public:
		/// Creates a window, returning an empty optional if creation fails.
		/// @param specs Requested title, size, and window capabilities.
		/// @return A valid engine handle on success, or empty if creation fails.
		virtual std::optional<WindowHandle> create_window(const WindowDesc& specs) = 0;
		/// Retrieves one supported event and returns false when none is available.
		/// @param outEvent Receives the translated event when one is available.
		/// @return True if an event was written to outEvent.
		virtual bool poll_event(WindowEvent& outEvent) = 0;
		/// Returns the drawable pixel size used to configure the renderer.
		/// @param windowRef Engine handle for the window to query.
		/// @return Drawable dimensions in pixels, or an empty extent for an invalid handle.
		virtual softphysics::core::Extent2D get_drawable_size(WindowHandle windowRef) = 0;
		/// Destroys the specified window and releases its native resources.
		/// @param windowRef Engine handle for the window to destroy.
		virtual void destroy_window(WindowHandle windowRef) = 0;

		virtual ~IWindowSystem() = default;
	};
};
