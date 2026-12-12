#include "Aquila/Graphics/Resources/FlattenModel.h"

#include "Aquila/Foundation/Math/Math.h"

namespace Aquila::Graphics::Resources {

namespace {

Vec3 direction_or(const Vec3 &moved, const Vec3 &original) {
	const F32 length = Math::length(moved);
	return length > 0.F ? moved / length : original;
}

void append_instance(const Mesh &mesh, const Mat4 &transform, MeshData &data) {
	const Mat3 direction = Mat3(transform);
	const Mat3 normal = glm::determinant(direction) != 0.F ? glm::transpose(glm::inverse(direction)) : direction;
	const auto first_vertex = static_cast<Uint32>(data.vertices.size());
	const auto first_index = static_cast<Uint32>(data.indices.size());

	for (RHI::Vertex vertex : mesh.get_vertices()) {
		vertex.pos = Vec3(transform * Vec4(vertex.pos, 1.F));
		vertex.normals = direction_or(normal * vertex.normals, vertex.normals);
		vertex.tangent = Vec4(direction_or(direction * Vec3(vertex.tangent), Vec3(vertex.tangent)), vertex.tangent.w);
		data.vertices.push_back(vertex);
	}
	for (Uint32 index : mesh.get_indices()) {
		data.indices.push_back(index + first_vertex);
	}
	data.primitives.push_back({
		.first_index = first_index,
		.first_vertex = first_vertex,
		.index_count = static_cast<Uint32>(data.indices.size()) - first_index,
		.vertex_count = mesh.get_vertex_count(),
	});
}

void center_at_origin(std::vector<RHI::Vertex> &vertices) {
	if (vertices.empty()) {
		return;
	}
	Vec3 min_corner = vertices.front().pos;
	Vec3 max_corner = vertices.front().pos;
	for (const RHI::Vertex &vertex : vertices) {
		min_corner = Math::min(min_corner, vertex.pos);
		max_corner = Math::max(max_corner, vertex.pos);
	}
	const Vec3 center = (min_corner + max_corner) * 0.5F;
	for (RHI::Vertex &vertex : vertices) {
		vertex.pos -= center;
	}
}

}

MeshData flatten_model(const Model &model) {
	MeshData data;
	for (const ModelInstance &instance : model.instances) {
		if (instance.part < model.parts.size() && model.parts[instance.part].mesh) {
			append_instance(*model.parts[instance.part].mesh, instance.transform, data);
		}
	}
	center_at_origin(data.vertices);
	return data;
}

}
