#pragma once
#include "Aquila/Foundation/Math/Geometry/Frustum.h"
#include "Aquila/Foundation/PrimitiveTypes.h"
#include "Aquila/Graphics/RenderGraph/RGTypes.h"
#include "Aquila/Rendering/LightData.h"
#include "Aquila/Rendering/RenderSettings.h"

namespace Aquila::SceneManagement {
class Scene;
}

namespace Aquila::GFX {
class GfxSwapchain;
}

namespace Aquila::Rendering {

class SceneFrameData;

/// Scene color is linear HDR, already multiplied by the camera exposure. Display color is what ends up on screen:
/// tone mapped and sRGB encoded by ToneMapSystem. Overlays that shouldn't be exposed (grid, outline, UI) draw into it.
inline constexpr RHI::TextureFormat SCENE_COLOR_FORMAT = RHI::TextureFormat::RGBA16F;
inline constexpr RHI::TextureFormat DISPLAY_COLOR_FORMAT = RHI::TextureFormat::RGBA8;

/// What a system gets every frame. The h_* handles are how systems pass graph resources to each other:
/// a system that writes one must store the new handle back, so the next system reads the latest version.
struct FrameContext {
	SceneManagement::Scene *scene = nullptr;

	Mat4 view = Mat4(1.F);
	Mat4 projection = Mat4(1.F);
	Mat4 view_projection = Mat4(1.F);
	/// Of `view_projection`, for culling SceneFrameData::get_meshes(). Keeps everything when there's no camera.
	Math::Geometry::Frustum::Frustum camera_frustum;
	Vec3 camera_position = {};
	/// The primary camera's emissive glow.
	bool bloom = false;
	F32 bloom_intensity = 0.F;

	Graphics::RG::RGTextureHandle h_scene_color;
	Graphics::RG::RGTextureHandle h_display_color;
	Graphics::RG::RGTextureHandle h_depth;
	Graphics::RG::RGTextureHandle h_object_picking;

	/// Scene color with bloom mixed in, what ToneMapSystem reads. Only valid when BloomSystem ran this frame.
	Graphics::RG::RGTextureHandle h_bloom_final;

	std::array<Graphics::RG::RGTextureHandle, SHADOW_CASCADE_COUNT> h_shadow_maps;
	Graphics::RG::RGTextureHandle h_local_shadow_atlas;

	Graphics::RG::RGBufferHandle h_cluster_aab_bs;
	Graphics::RG::RGBufferHandle h_light_list;
	Graphics::RG::RGBufferHandle h_cluster_light_info;

	GFX::GfxSwapchain *swapchain = nullptr;
	Uint32 swapchain_image_index = 0;
	bool swapchain_replaced = false;

	Uint32 width = 0;
	Uint32 height = 0;
	F32 delta_time = 0.F;

	SceneFrameData *frame_data = nullptr;
	Uint32 frame_slot = 0;

	const RenderSettings *settings = nullptr;
};

} // namespace Aquila::Rendering
