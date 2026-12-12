#include "Aquila/Rendering/Systems/TransparentSystem.h"
#include "Aquila/Foundation/FrameScheduler.h"
#include "Aquila/GFX/GfxCommandList.h"
#include "Aquila/GFX/GfxContext.h"
#include "Aquila/Graphics/Material/Material.h"
#include "Aquila/Graphics/RenderGraph/RGGraph.h"
#include "Aquila/Graphics/RenderGraph/RGPassBuilder.h"
#include "Aquila/Rendering/FrameContext.h"
#include "Aquila/Rendering/MeshPushConstants.h"
#include "Aquila/Rendering/SceneFrameData.h"

namespace Aquila::Rendering {

using namespace Graphics;

void TransparentSystem::add_passes(RG::RenderGraph &graph, FrameContext &ctx) {
	if (ctx.scene == nullptr || (ctx.settings != nullptr && ctx.settings->debug_view != DebugView::Lit)) {
		return;
	}

	struct Draw {
		Ref<Material> material;
		Ref<GFX::GfxMesh> gpu_mesh;
		Mat4 model;
		Uint32 material_index = 0;
		Uint32 receives_shadows = 0;
		F32 distance = 0.F;
	};

	std::vector<Draw> draws;
	bool animated = false;
	for (const MeshDraw &draw : ctx.frame_data->get_meshes()) {
		const Ref<Material> &material = draw.material;
		if (!material || material->get_blend_mode() != BlendMode::Transparent ||
			material->get_domain() == Shader::ShaderDomain::Fullscreen) {
			continue;
		}
		animated = animated || material->uses_time();
		if (!ctx.camera_frustum.intersects(draw.bounds)) {
			continue;
		}
		const Vec3 offset = Vec3(draw.model[3]) - ctx.camera_position;
		draws.push_back({
			.material = material,
			.gpu_mesh = draw.gpu_mesh,
			.model = draw.model,
			.material_index = draw.material_index,
			.receives_shadows = static_cast<Uint32>(draw.receive_shadows),
			.distance = glm::dot(offset, offset),
		});
	}
	if (draws.empty()) {
		return;
	}
	std::ranges::sort(draws, std::ranges::greater{}, &Draw::distance);
	if (animated) {
		Foundation::FrameScheduler::get()->request_frame();
	}

	auto *frame_data = ctx.frame_data;
	const Uint32 frame_slot = ctx.frame_slot;

	graph.add_pass(
		"Transparent",
		[&ctx](RG::RGPassBuilder &builder) {
			builder.read_buffer(ctx.h_light_list, RG::ResourceState::ShaderRead);
			builder.read_buffer(ctx.h_cluster_light_info, RG::ResourceState::ShaderRead);
			for (auto &shadow_handle : ctx.h_shadow_maps) {
				if (shadow_handle.is_valid()) {
					builder.read_texture(shadow_handle, RG::ResourceState::ShaderRead);
				}
			}
			if (ctx.h_local_shadow_atlas.is_valid()) {
				builder.read_texture(ctx.h_local_shadow_atlas, RG::ResourceState::ShaderRead);
			}
			ctx.h_scene_color = builder.set_color_attachment(0, ctx.h_scene_color, RG::AttachmentLoadOp::Load,
															 RG::AttachmentStoreOp::Store);
			ctx.h_depth =
				builder.set_depth_attachment(ctx.h_depth, RG::AttachmentLoadOp::Load, RG::AttachmentStoreOp::Store,
											 RG::AttachmentLoadOp::DontCare, RG::AttachmentStoreOp::DontCare, true);
		},
		[draws = std::move(draws), frame_data, frame_slot](GFX::GfxCommandList &cmd, RG::RGRegistry &) {
			Material *bound = nullptr;
			for (const Draw &draw : draws) {
				if (draw.material.get() != bound) {
					bound = draw.material.get();
					bound->flush(frame_slot);
					bound->bind(cmd, 1, frame_slot);
					cmd.bind_descriptor_set(0, frame_data->get_descriptor_set(frame_slot));
				}
				MeshPushConstants push{ .model = draw.model,
										.material_index = draw.material_index,
										.receives_shadows = draw.receives_shadows,
										.alpha_cutoff = -1.F,
										.transparent = 1 };
				cmd.push_constants(push, RHI::ShaderStageFlags::Vertex | RHI::ShaderStageFlags::Fragment);
				cmd.bind_vertex_buffer(draw.gpu_mesh->get_vertex_buffer());
				cmd.bind_index_buffer(draw.gpu_mesh->get_index_buffer());
				cmd.draw_indexed(draw.gpu_mesh->get_index_count());
			}
		});
}

} // namespace Aquila::Rendering
