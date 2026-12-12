#ifndef AQUILA_RENDERING_MESH_DRAW_H
#define AQUILA_RENDERING_MESH_DRAW_H

#include "Aquila/Foundation/Math/Geometry/AABB.h"
#include "Aquila/Foundation/PrimitiveTypes.h"

#include <entt.h>

namespace Aquila::GFX {
class GfxMesh;
}

namespace Aquila::Graphics {
class Material;
}

namespace Aquila::Graphics::Resources {
class Mesh;
}

namespace Aquila::Rendering {

/// A mesh that's visible this frame. SceneFrameData::update() collects them once, so systems neither walk the scene
/// nor check visibility or build materials: they read SceneFrameData::get_meshes() and cull it against their view.
struct MeshDraw {
	entt::entity entity = entt::null;
	Ref<Graphics::Resources::Mesh> mesh;
	/// Its GPU copy, one per Mesh, shared by every system (GpuMeshCache).
	Ref<GFX::GfxMesh> gpu_mesh;
	/// Already built (ensure_material). Null without a MaterialComponent, or when even the standard shader failed.
	Ref<Graphics::Material> material;
	Uint32 material_index = 0;
	Mat4 model = Mat4(1.F);
	/// The mesh's bounding box in world space.
	Math::Geometry::AABB::AABB bounds{};
	bool cast_shadows = true;
	bool receive_shadows = true;
};

}

#endif
