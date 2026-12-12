#pragma once
#include "Aquila/Rendering/FrameContext.h"
#include "Aquila/Rendering/Systems/RenderingSystemBase.h"
#include "Aquila/Graphics/Material/Material.h"
#include "Aquila/Graphics/Shader/ReloadablePipeline.h"

namespace Aquila::Rendering {

/// Cascaded shadow maps for the sun, plus the point/spot shadow atlas SceneFrameData lays out. Adds no passes when
/// nothing casts shadows, Show > Shadows is off, or the debug view doesn't need them. Transparent materials cast no
/// shadow, masked ones draw with their material's depth pipeline so the cut out holes let light through.
class ShadowSystem : public RenderingSystemBase {
  public:
	ShadowSystem() = default;
	~ShadowSystem() override = default;

	void on_init(GFX::GfxContext &ctx) override;
	void add_passes(Graphics::RG::RenderGraph &graph, FrameContext &ctx) override;

  private:
	struct Caster {
		Ref<GFX::GfxMesh> gpu_mesh;
		Mat4 model;
		Ref<Graphics::Material> masked;
		Math::Geometry::AABB::AABB bounds;
	};

	struct DrawState {
		SceneFrameData *frame_data = nullptr;
		Uint32 frame_slot = 0;
		GFX::GfxPipeline *pipeline = nullptr;
		Graphics::Material *material = nullptr;
	};

	using Casters = Ref<const std::vector<Caster>>;

	/// Opaque casters first, then masked ones grouped by material.
	[[nodiscard]] Casters collect_casters(FrameContext &ctx);
	/// Indices of the casters `view_proj` sees, in order.
	[[nodiscard]] static std::vector<Uint32> cull_casters(const std::vector<Caster> &casters, const Mat4 &view_proj);
	void draw_caster(GFX::GfxCommandList &cmd, const Caster &caster, const Mat4 &view_proj, DrawState &state);
	/// Null `casters` only imports the atlas, so its readers still get it.
	void add_local_pass(Graphics::RG::RenderGraph &graph, FrameContext &ctx, const Casters &casters);
	/// Null `casters` only imports the maps, so their readers still get them.
	void add_cascade_passes(Graphics::RG::RenderGraph &graph, FrameContext &ctx, const Casters &casters);

	Ref<Graphics::Shader::ReloadablePipeline> m_pipeline;
};

} // namespace Aquila::Rendering
