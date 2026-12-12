#ifndef AQUILA_RENDERING_GPU_MESH_CACHE_H
#define AQUILA_RENDERING_GPU_MESH_CACHE_H

#include "Aquila/Foundation/PrimitiveTypes.h"

namespace Aquila::GFX {
class GfxContext;
class GfxMesh;
}

namespace Aquila::Graphics::Resources {
class Mesh;
}

namespace Aquila::Rendering {

/// One GPU copy of every Mesh the renderer draws, shared by all render systems. A mesh that changed (its revision
/// moved) is uploaded again, the copy of a mesh nobody holds any more is dropped. Main thread.
class GpuMeshCache {
  public:
	/// The copies of `meshes`, in order. The missing ones are uploaded together, in one submit.
	[[nodiscard]] std::vector<Ref<GFX::GfxMesh>> get(GFX::GfxContext &ctx,
													 std::span<const Ref<Graphics::Resources::Mesh>> meshes);
	[[nodiscard]] Ref<GFX::GfxMesh> get(GFX::GfxContext &ctx, const Ref<Graphics::Resources::Mesh> &mesh);

  private:
	struct Entry {
		std::weak_ptr<Graphics::Resources::Mesh> mesh;
		Uint64 revision = 0;
		Ref<GFX::GfxMesh> gpu;
	};

	std::unordered_map<const Graphics::Resources::Mesh *, Entry> m_entries;
};

}

#endif
