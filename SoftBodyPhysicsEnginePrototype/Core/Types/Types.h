// Common, renderer- and window-system-independent value types.

#pragma once

#include <cstdint>

namespace softphysics::core
{
    /// Pixel dimensions shared by window and rendering interfaces.
    struct Extent2D
    {
        /// Width in logical or drawable pixels, as indicated by the calling API.
        std::uint32_t width = 1280;
        /// Height in logical or drawable pixels, as indicated by the calling API.
        std::uint32_t height = 720;
    };

}
