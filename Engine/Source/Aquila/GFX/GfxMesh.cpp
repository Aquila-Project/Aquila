#include "Aquila/GFX/GfxMesh.h"
#include "Aquila/GFX/GfxContext.h"

namespace Aquila::GFX {

namespace {

constexpr Uint64 K_STAGING_ALIGNMENT = 16;

Uint64 aligned(Uint64 offset) {
	return (offset + K_STAGING_ALIGNMENT - 1) / K_STAGING_ALIGNMENT * K_STAGING_ALIGNMENT;
}

}

Ref<GfxMesh> GfxMesh::create(GfxContext &ctx, std::span<const RHI::Vertex> vertices, std::span<const Uint32> indices) {
	const GfxMeshData data{ .vertices = vertices, .indices = indices };
	return create_many(ctx, std::span<const GfxMeshData>(&data, 1)).front();
}

std::vector<Ref<GfxMesh>> GfxMesh::create_many(GfxContext &ctx, std::span<const GfxMeshData> meshes) {
	Uint64 staging_size = 0;
	for (const GfxMeshData &data : meshes) {
		staging_size = aligned(aligned(staging_size + data.vertices.size_bytes()) + data.indices.size_bytes());
	}
	auto staging = ctx.create_buffer({
		.size = std::max<Uint64>(staging_size, 1),
		.usage = RHI::BufferUsage::TransferSrc,
		.domain = RHI::MemoryDomain::CpuOnly,
		.debug_name = "GfxMesh_Stage",
	});

	std::vector<Ref<GfxMesh>> created;
	std::vector<BufferCopy> copies;
	created.reserve(meshes.size());
	copies.reserve(meshes.size() * 2);
	Uint64 offset = 0;
	for (const GfxMeshData &data : meshes) {
		auto mesh = Ref<GfxMesh>(new GfxMesh());
		mesh->m_index_count = static_cast<Uint32>(data.indices.size());
		mesh->m_vertex_buffer = ctx.create_buffer({
			.size = data.vertices.size_bytes(),
			.usage = RHI::BufferUsage::VertexBuffer | RHI::BufferUsage::TransferDst,
			.domain = RHI::MemoryDomain::GpuOnly,
			.debug_name = "GfxMesh_VB",
		});
		mesh->m_index_buffer = ctx.create_buffer({
			.size = data.indices.size_bytes(),
			.usage = RHI::BufferUsage::IndexBuffer | RHI::BufferUsage::TransferDst,
			.domain = RHI::MemoryDomain::GpuOnly,
			.debug_name = "GfxMesh_IB",
		});

		const auto stage = [&](const void *bytes, Uint64 size, GfxBuffer &destination) {
			if (size > 0) {
				staging->write(bytes, size, offset);
				copies.push_back(
					{ .src = *staging, .dst = destination, .size = size, .src_offset = offset, .dst_offset = 0 });
			}
			offset = aligned(offset + size);
		};
		stage(data.vertices.data(), data.vertices.size_bytes(), *mesh->m_vertex_buffer);
		stage(data.indices.data(), data.indices.size_bytes(), *mesh->m_index_buffer);
		created.push_back(std::move(mesh));
	}

	ctx.copy_buffers(copies);
	ctx.destroy_immediate_buffer(*staging);
	return created;
}

} // namespace Aquila::GFX
