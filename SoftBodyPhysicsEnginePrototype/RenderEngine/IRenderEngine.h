// Renderer adapter contract. Implementations translate these operations into a graphics API.

#pragma once

#include "../Core/Types/Types.h"
#include "../Window/WindowTypes.h"
#include "RenderTypes.h"

namespace softphysics::renderengine
{
    /// Graphics-independent renderer operations used by the application.
	/// API-specific resources and synchronization stay inside each adapter.
	class IRenderEngine {
	public:
		/// Creates renderer resources for an existing window and drawable size.
		/// @param window Engine-owned handle for the window to render into.
		/// @param initialDrawableSize Initial framebuffer dimensions in pixels.
		/// @return True when the adapter is ready to render.
		virtual bool initialize(
			softphysics::window::WindowHandle window,
			softphysics::core::Extent2D initialDrawableSize) = 0;
		/// Updates swapchain or framebuffer resources after a drawable resize.
		/// @param updatedSize New drawable dimensions in pixels.
		/// @return True when size-dependent resources were updated successfully.
		virtual bool resize(softphysics::core::Extent2D updatedSize) = 0;
		/// Sets the view and projection parameters for subsequent draws.
		/// @param camera Camera position, orientation, and projection settings.
		/// @return True when the camera state is accepted.
		virtual bool set_camera(const softphysics::renderengine::Camera3D& camera) = 0;
		/// Begins recording or preparing the next frame.
		/// @return True when a frame can be rendered.
		virtual bool begin_frame() = 0;
		/// Sets the frame clear color.
		/// @param color Linear RGBA color used to clear the render target.
		virtual void clear(softphysics::renderengine::LinearColor color) = 0;
		/// Uploads a mesh and returns an invalid handle if creation fails.
		/// @param mesh CPU-side vertex and index data to upload.
		/// @return A valid handle on success; an invalid handle on failure.
		virtual softphysics::renderengine::MeshHandle create_mesh(
			const softphysics::renderengine::MeshData& mesh) = 0;
		/// Updates vertex attributes while retaining the mesh's existing topology.
		/// @param mesh Handle returned by create_mesh.
		/// @param vertices Updated vertex attributes; the count must match the original mesh.
		/// @return True when the vertex buffer was updated.
		virtual bool update_mesh_vertices(
			softphysics::renderengine::MeshHandle mesh,
			const std::vector<softphysics::renderengine::MeshVertex>& vertices) = 0;
		/// Releases the GPU resources associated with a mesh handle.
		/// @param mesh Mesh handle to destroy.
		virtual void destroy_mesh(softphysics::renderengine::MeshHandle mesh) = 0;
		/// Queues a mesh draw using the supplied world transform.
		/// @param mesh Mesh handle to draw.
		/// @param transform World-space translation, rotation, and scale.
		virtual void draw_mesh(
			softphysics::renderengine::MeshHandle mesh,
			const softphysics::renderengine::Transform3D& transform) = 0;
		/// Submits the frame for display; returns false if presentation fails.
		/// @return True when the frame is submitted successfully.
		virtual bool present() = 0;
		/// Releases renderer resources and detaches the adapter from its window.
		virtual void shutdown() = 0;

		virtual ~IRenderEngine() = default;
	};
}
