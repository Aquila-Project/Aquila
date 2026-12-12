#include "Aquila/Rendering/GpuMeshCache.h"

#include "Aquila/GFX/GfxMesh.h"
#include "Aquila/Graphics/Resources/Mesh.h"

namespace Aquila::Rendering {

std::vector<Ref<GFX::GfxMesh>> GpuMeshCache::get(GFX::GfxContext &ctx,
												 std::span<const Ref<Graphics::Resources::Mesh>> meshes) {
	std::erase_if(m_entries, [](const auto &entry) { return entry.second.mesh.expired(); });

	std::vector<Ref<Graphics::Resources::Mesh>> missing;
	std::unordered_set<const Graphics::Resources::Mesh *> queued;
	for (const Ref<Graphics::Resources::Mesh> &mesh : meshes) {
		const auto it = m_entries.find(mesh.get());
		const bool current =
			it != m_entries.end() && it->second.mesh.lock() == mesh && it->second.revision == mesh->get_revision();
		if (!current && queued.insert(mesh.get()).second) {
			missing.push_back(mesh);
		}
	}

	if (!missing.empty()) {
		std::vector<GFX::GfxMeshData> uploads;
		uploads.reserve(missing.size());
		for (const Ref<Graphics::Resources::Mesh> &mesh : missing) {
			uploads.push_back({ .vertices = mesh->get_vertices(), .indices = mesh->get_indices() });
		}
		std::vector<Ref<GFX::GfxMesh>> uploaded = GFX::GfxMesh::create_many(ctx, uploads);
		for (Usize i = 0; i < missing.size(); ++i) {
			const Ref<Graphics::Resources::Mesh> &mesh = missing[i];
			m_entries[mesh.get()] = { .mesh = mesh, .revision = mesh->get_revision(), .gpu = std::move(uploaded[i]) };
		}
	}

	std::vector<Ref<GFX::GfxMesh>> found;
	found.reserve(meshes.size());
	for (const Ref<Graphics::Resources::Mesh> &mesh : meshes) {
		found.push_back(m_entries.at(mesh.get()).gpu);
	}
	return found;
}

Ref<GFX::GfxMesh> GpuMeshCache::get(GFX::GfxContext &ctx, const Ref<Graphics::Resources::Mesh> &mesh) {
	return get(ctx, std::span<const Ref<Graphics::Resources::Mesh>>(&mesh, 1)).front();
}

}
