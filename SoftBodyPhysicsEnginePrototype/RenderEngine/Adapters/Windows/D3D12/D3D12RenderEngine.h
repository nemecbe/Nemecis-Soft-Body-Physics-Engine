#pragma once

#include <memory>

#include "../../../IRenderEngine.h"
#include "../../../../Window/Platform/Win32/IWin32WindowAccess.h"

namespace softphysics::renderengine::windows::d3d12
{
    /// Windows Direct3D 12 implementation of the portable renderer contract.
    class D3D12RenderEngine final : public IRenderEngine
    {
    public:
        /// Uses a window-system bridge to retrieve the HWND required by DXGI.
        explicit D3D12RenderEngine(softphysics::window::IWin32WindowAccess& windowAccess);
        /// Releases renderer resources if shutdown has not already done so.
        ~D3D12RenderEngine() override;

        D3D12RenderEngine(const D3D12RenderEngine&) = delete;
        D3D12RenderEngine& operator=(const D3D12RenderEngine&) = delete;

        /// Creates the D3D12 device, swapchain, and frame resources for the window.
        /// @param window Engine-owned handle for the SDL window.
        /// @param initialDrawableSize Initial drawable size in physical pixels.
        /// @return True when the renderer is ready to create and draw meshes.
        bool initialize(
            softphysics::window::WindowHandle window,
            softphysics::core::Extent2D initialDrawableSize) override;
        /// Recreates size-dependent swapchain and depth resources.
        /// @param updatedSize New drawable dimensions in physical pixels.
        /// @return True when the renderer is resized successfully.
        bool resize(softphysics::core::Extent2D updatedSize) override;
		/// Sets the camera used to build view and projection constants.
		/// @param camera View position, target, up vector, and projection distances.
		/// @return True when the camera values are valid.
        bool set_camera(const Camera3D& camera) override;
		/// Acquires the current frame's command allocator and render target.
		/// @return True when frame recording can proceed.
        bool begin_frame() override;
		/// Clears the active color render target.
		/// @param color Linear RGBA clear color.
        void clear(LinearColor color) override;
		/// Uploads vertex and index buffers for a mesh.
		/// @param mesh CPU-side mesh data.
		/// @return Renderer handle, or invalid handle if upload fails.
        MeshHandle create_mesh(const MeshData& mesh) override;
		/// Replaces the mesh vertex buffer contents while preserving indices.
		/// @param mesh Renderer handle to update.
		/// @param vertices New vertex attributes matching the mesh's original vertex count.
		/// @return True when the update succeeds.
        bool update_mesh_vertices(
            MeshHandle mesh,
            const std::vector<MeshVertex>& vertices) override;
		/// Releases buffers associated with a mesh handle.
		/// @param mesh Mesh handle to release.
        void destroy_mesh(MeshHandle mesh) override;
		/// Records an indexed draw for a mesh and world transform.
		/// @param mesh Mesh handle to draw.
		/// @param transform World transform applied to the mesh.
        void draw_mesh(MeshHandle mesh, const Transform3D& transform) override;
		/// Submits the command list and presents the swapchain image.
		/// @return True when GPU submission and presentation succeed.
        bool present() override;
		/// Waits for outstanding GPU work and releases D3D12 resources.
        void shutdown() override;

    private:
        struct Impl;
        std::unique_ptr<Impl> impl_;
    };
}
