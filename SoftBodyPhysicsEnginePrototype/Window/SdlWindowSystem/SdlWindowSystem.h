#pragma once

#include <cstdint>
#include <optional>
#include <unordered_map>
#include <SDL3/SDL.h>

#include "../IWindowSystem.h"
#include "../Platform/Win32/IWin32WindowAccess.h"

namespace softphysics::window {
	/// SDL-backed window-system adapter with stable engine-owned window handles.
	class SdlWindowSystem final : public IWindowSystem, public IWin32WindowAccess {
	private:
		std::uint64_t nextWindowId = 1;
		bool sdlInitialized = false;
		// Public handles are stable engine IDs; SDL IDs are only used to map incoming events.
		std::unordered_map<std::uint64_t, SDL_Window*> windowsByHandle;
		std::unordered_map<SDL_WindowID, WindowHandle> handlesBySdlId;

	public:
		/// Destroys remaining windows and shuts down SDL if this instance initialized it.
		~SdlWindowSystem() override;
		/// Creates an SDL window matching the portable description.
		/// @param specs Requested title, size, and window capabilities.
		/// @return A valid engine handle on success, or empty if creation fails.
		std::optional<WindowHandle> create_window(const WindowDesc& specs) override;
		/// Converts the next supported SDL event into a portable event value.
		/// @param outEvent Receives the event when one is available.
		/// @return True when a supported event was written to outEvent.
		bool poll_event(WindowEvent& outEvent) override;
		/// Returns drawable pixel dimensions, or an empty extent for an unknown handle.
		/// @param windowRef Engine handle for the window to query.
		/// @return Drawable dimensions in physical pixels.
		softphysics::core::Extent2D get_drawable_size(WindowHandle windowRef) override;
		/// Returns a borrowed HWND on Windows; other platforms return an empty optional.
		/// @param windowRef Engine handle for the window.
		/// @return Borrowed HWND as an opaque pointer on Windows, or empty when unavailable.
		std::optional<void*> get_win32_hwnd(WindowHandle windowRef) const override;
		/// Destroys the SDL window associated with an engine handle.
		/// @param windowRef Engine handle for the window to destroy.
		void destroy_window(WindowHandle windowRef) override;
	};
}
