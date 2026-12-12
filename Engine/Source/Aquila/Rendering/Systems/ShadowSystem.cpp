#include "Aquila/Rendering/Systems/ShadowSystem.h"
#include "Aquila/Foundation/EnginePaths.h"
#include "Aquila/Rendering/FrameContext.h"
#include "Aquila/Rendering/MeshPushConstants.h"
#include "Aquila/Rendering/SceneFrameData.h"
#include "Aquila/GFX/GfxContext.h"
#include "Aquila/GFX/GfxCommandList.h"
#include "Aquila/Graphics/RenderGraph/RGGraph.h"
#include "Aquila/Graphics/RenderGraph/RGPassBuilder.h"
#include "Aquila/RHI/Vulkan/VulkanShaderCompiler.h"
#include "Aquila/Foundation/Macros.h"
#include "Aquila/Foundation/SharedConstants.h"

namespace Aquila::Rendering {

using namespace Graphics;
using Aquila::Foundation::EnginePaths::shaders_dir;

struct ShadowPushConstants {
	Mat4 model;
	Mat4 cascade_view_proj;
};

void ShadowSystem::on_init(GFX::GfxContext &ctx) {
	RenderingSystemBase::on_init(ctx);

	m_pipeline = Shader::ReloadablePipeline::create(
		ctx, shaders_dir() + "ShadowDepth.slang", [](GFX::GfxContext &build_ctx) -> Ref<GFX::GfxPipeline> {
			std::vector<RHI::VulkanCompiledStage> stages;
			std::string err;
			if (!RHI::VulkanShaderCompiler::compile_file(shaders_dir() + "ShadowDepth.slang", stages, err)) {
				AQUILA_LOG_ERROR("ShadowSystem: shader compile failed: {}", err);
				return nullptr;
			}

			RHI::GraphicsPipelineDesc pipeline_descriptor{};
			for (auto &stage : stages) {
				if (stage.stage == VK_SHADER_STAGE_VERTEX_BIT) {
					pipeline_descriptor.vertex_shader = {
						.stage = RHI::ShaderStageFlags::Vertex,
						.spirv = stage.spirv,
						.entry_point = stage.entry_point_name,
					};
				}
			}

			pipeline_descriptor.color_formats = {};
			pipeline_descriptor.depth_format = RHI::TextureFormat::Depth32;
			pipeline_descriptor.topology = RHI::PrimitiveTopology::TriangleList;
			pipeline_descriptor.raster.cull_mode = RHI::CullMode::None;
			pipeline_descriptor.depth_stencil.depth_test = true;
			pipeline_descriptor.depth_stencil.depth_write = true;
			pipeline_descriptor.push_constants = {
				{ .stages = RHI::ShaderStageFlags::Vertex, .offset = 0, .size = sizeof(ShadowPushConstants) }
			};
			return build_ctx.create_graphics_pipeline(pipeline_descriptor);
		});
}

ShadowSystem::Casters ShadowSystem::collect_casters(FrameContext &ctx) {
	auto casters = std::make_shared<std::vector<Caster>>();
	for (const MeshDraw &draw : ctx.frame_data->get_meshes()) {
		if (!draw.cast_shadows) {
			continue;
		}
		Ref<Material> masked;
		if (draw.material) {
			const BlendMode blend = draw.material->get_blend_mode();
			if (blend == BlendMode::Transparent || draw.material->get_domain() == Shader::ShaderDomain::Fullscreen) {
				continue;
			}
			if (blend == BlendMode::Masked && draw.material->get_depth_pipeline() != nullptr) {
				masked = draw.material;
			}
		}
		casters->push_back({
			.gpu_mesh = draw.gpu_mesh,
			.model = draw.model,
			.masked = std::move(masked),
			.bounds = draw.bounds,
		});
	}
	std::ranges::stable_sort(*casters, {}, [](const Caster &caster) { return caster.masked.get(); });
	return casters;
}

std::vector<Uint32> ShadowSystem::cull_casters(const std::vector<Caster> &casters, const Mat4 &view_proj) {
	const Math::Geometry::Frustum::Frustum frustum(view_proj);
	std::vector<Uint32> visible;
	for (Uint32 i = 0; i < casters.size(); ++i) {
		if (frustum.intersects(casters[i].bounds)) {
			visible.push_back(i);
		}
	}
	return visible;
}

void ShadowSystem::draw_caster(GFX::GfxCommandList &cmd, const Caster &caster, const Mat4 &view_proj,
							   DrawState &state) {
	if (caster.masked) {
		Material *material = caster.masked.get();
		GFX::GfxPipeline *pipeline = material->get_depth_pipeline();
		if (state.pipeline != pipeline) {
			cmd.bind_pipeline(*pipeline);
			cmd.bind_descriptor_set(0, state.frame_data->get_descriptor_set(state.frame_slot));
			state.pipeline = pipeline;
			state.material = nullptr;
		}
		if (state.material != material) {
			material->flush(state.frame_slot);
			material->bind_descriptor_set(cmd, 1, state.frame_slot);
			state.material = material;
		}
		DepthPushConstants push_constants{ .model = caster.model,
										   .view_projection = view_proj,
										   .alpha_cutoff = material->get_data().alpha_cutoff };
		cmd.push_constants(push_constants, RHI::ShaderStageFlags::Vertex | RHI::ShaderStageFlags::Fragment);
	} else {
		GFX::GfxPipeline *pipeline = &m_pipeline->get();
		if (state.pipeline != pipeline) {
			cmd.bind_pipeline(*pipeline);
			state.pipeline = pipeline;
			state.material = nullptr;
		}
		ShadowPushConstants push_constants{ .model = caster.model, .cascade_view_proj = view_proj };
		cmd.push_constants(push_constants, RHI::ShaderStageFlags::Vertex);
	}
	cmd.bind_vertex_buffer(caster.gpu_mesh->get_vertex_buffer());
	cmd.bind_index_buffer(caster.gpu_mesh->get_index_buffer());
	cmd.draw_indexed(caster.gpu_mesh->get_index_count());
}

void ShadowSystem::add_passes(RG::RenderGraph &graph, FrameContext &ctx) {
	const bool lit = ctx.settings == nullptr || ctx.settings->debug_view == DebugView::Lit;
	const bool shows_cascades = lit || ctx.settings->debug_view == DebugView::ShadowCascades;
	const bool draw_local =
		lit && !ctx.frame_data->get_local_shadow_views().empty() && m_pipeline && m_pipeline->is_valid();
	const bool draw_cascades = shows_cascades && ctx.frame_data->shadows_enabled();

	const Casters casters = (draw_local || draw_cascades) ? collect_casters(ctx) : nullptr;
	add_local_pass(graph, ctx, draw_local ? casters : nullptr);
	add_cascade_passes(graph, ctx, draw_cascades ? casters : nullptr);
}

void ShadowSystem::add_local_pass(RG::RenderGraph &graph, FrameContext &ctx, const Casters &casters) {
	auto *frame_data = ctx.frame_data;
	const RG::RGTextureHandle atlas =
		graph.import_texture(&frame_data->get_local_shadow_atlas(ctx.frame_slot), "LocalShadowAtlas");
	ctx.h_local_shadow_atlas = atlas;
	if (!casters) {
		return;
	}

	struct Tile {
		SceneFrameData::LocalShadowView view;
		std::vector<Uint32> casters;
	};

	const auto &views = frame_data->get_local_shadow_views();
	auto tiles = std::make_shared<std::vector<Tile>>();
	tiles->reserve(views.size());
	for (const SceneFrameData::LocalShadowView &shadow_view : views) {
		tiles->push_back({ .view = shadow_view, .casters = cull_casters(*casters, shadow_view.view_proj) });
	}

	graph.add_pass(
		"LocalShadows",
		[&ctx, atlas](RG::RGPassBuilder &builder) {
			ctx.h_local_shadow_atlas = builder.set_depth_attachment(
				atlas, RG::AttachmentLoadOp::Clear, RG::AttachmentStoreOp::Store, RG::AttachmentLoadOp::DontCare,
				RG::AttachmentStoreOp::DontCare, false, RG::ClearDepth{ .depth = 1.F });
		},
		[this, casters, tiles, frame_data, frame_slot = ctx.frame_slot](GFX::GfxCommandList &cmd, RG::RGRegistry &) {
			DrawState state{ .frame_data = frame_data, .frame_slot = frame_slot };
			for (const Tile &tile : *tiles) {
				const auto size = static_cast<F32>(tile.view.size);
				cmd.set_viewport(static_cast<F32>(tile.view.x), static_cast<F32>(tile.view.y), size, size);
				cmd.set_scissor(static_cast<Int32>(tile.view.x), static_cast<Int32>(tile.view.y), tile.view.size,
								tile.view.size);
				for (const Uint32 index : tile.casters) {
					draw_caster(cmd, (*casters)[index], tile.view.view_proj, state);
				}
			}
		});
}

void ShadowSystem::add_cascade_passes(RG::RenderGraph &graph, FrameContext &ctx, const Casters &casters) {
	auto *frame_data = ctx.frame_data;
	const Uint32 frame_slot = ctx.frame_slot;
	if (!casters) {
		for (Uint32 cascade = 0; cascade < SHADOW_CASCADE_COUNT; ++cascade) {
			ctx.h_shadow_maps[cascade] =
				graph.import_texture(&frame_data->get_shadow_map(frame_slot, cascade), "ShadowMap");
		}
		return;
	}

	const F32 size = static_cast<F32>(SceneFrameData::K_SHADOW_MAP_SIZE);
	const auto &cascade_vp = frame_data->get_cascade_view_proj();

	for (Uint32 cascade = 0; cascade < SHADOW_CASCADE_COUNT; ++cascade) {
		RG::RGTextureHandle handle =
			graph.import_texture(&frame_data->get_shadow_map(frame_slot, cascade), "ShadowMap");
		const Mat4 view_proj = cascade_vp[cascade];
		std::vector<Uint32> visible = cull_casters(*casters, view_proj);

		graph.add_pass(
			"ShadowCascade" + std::to_string(cascade),
			[&ctx, cascade, handle](RG::RGPassBuilder &builder) {
				ctx.h_shadow_maps[cascade] = builder.set_depth_attachment(
					handle, RG::AttachmentLoadOp::Clear, RG::AttachmentStoreOp::Store, RG::AttachmentLoadOp::DontCare,
					RG::AttachmentStoreOp::DontCare, /*readOnly=*/false, RG::ClearDepth{ .depth = 1.F });
			},
			[this, casters, visible = std::move(visible), view_proj, size, frame_data,
			 frame_slot](GFX::GfxCommandList &cmd, RG::RGRegistry &) {
				cmd.set_viewport(0.F, 0.F, size, size);
				cmd.set_scissor(0, 0, static_cast<Uint32>(size), static_cast<Uint32>(size));
				if (!m_pipeline || !m_pipeline->is_valid() || visible.empty()) {
					return;
				}
				DrawState state{ .frame_data = frame_data, .frame_slot = frame_slot };
				for (const Uint32 index : visible) {
					draw_caster(cmd, (*casters)[index], view_proj, state);
				}
			});
	}
}

} // namespace Aquila::Rendering
