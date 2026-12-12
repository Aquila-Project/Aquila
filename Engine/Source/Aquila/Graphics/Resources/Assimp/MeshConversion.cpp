#include "Resources/Assimp/MeshConversion.h"

#include "Aquila/Foundation/Math/Math.h"

namespace Aquila::Graphics::Resources {

namespace {

Vec3 to_engine_space(const aiVector3D &v) {
	return { -v.x, v.y, v.z };
}

RHI::Vertex to_vertex(const aiMesh &mesh, Uint32 index, const NodeTransform &transform) {
	RHI::Vertex v{};
	v.pos = to_engine_space(transform.point * mesh.mVertices[index]);
	v.color = Vec3(1.F);
	v.normals =
		mesh.HasNormals() ? Math::normalize(to_engine_space(transform.normal * mesh.mNormals[index])) : Vec3(0, 1, 0);
	if (mesh.HasTextureCoords(0)) {
		v.texcoord = Vec2(mesh.mTextureCoords[0][index].x, 1.F - mesh.mTextureCoords[0][index].y);
	}

	if (mesh.HasTangentsAndBitangents() && mesh.HasNormals()) {
		const Vec3 t = Math::normalize(to_engine_space(transform.direction * mesh.mTangents[index]));
		const Vec3 b = Math::normalize(to_engine_space(transform.direction * mesh.mBitangents[index]));
		const F32 handedness = (Math::dot(Math::cross(v.normals, t), b) < 0.F) ? -1.F : 1.F;
		v.tangent = Vec4(t, handedness);
	} else {
		v.tangent = Vec4(1, 0, 0, -1);
	}
	return v;
}

void generate_tangents(MeshData &data, Uint32 first_vertex, Uint32 first_index) {
	const Usize count = data.vertices.size() - first_vertex;
	std::vector<Vec3> along_u(count, Vec3(0.F));
	std::vector<Vec3> image_up(count, Vec3(0.F));
	for (Usize i = first_index; i + 2 < data.indices.size(); i += 3) {
		const std::array<Uint32, 3> corners = { data.indices[i] - first_vertex, data.indices[i + 1] - first_vertex,
												data.indices[i + 2] - first_vertex };
		const RHI::Vertex &a = data.vertices[first_vertex + corners[0]];
		const RHI::Vertex &b = data.vertices[first_vertex + corners[1]];
		const RHI::Vertex &c = data.vertices[first_vertex + corners[2]];
		const Vec3 e1 = b.pos - a.pos;
		const Vec3 e2 = c.pos - a.pos;
		const Vec2 d1 = b.texcoord - a.texcoord;
		const Vec2 d2 = c.texcoord - a.texcoord;
		const F32 det = (d1.x * d2.y) - (d2.x * d1.y);
		if (det == 0.F) {
			continue;
		}
		const F32 sign = det < 0.F ? -1.F : 1.F;
		for (Uint32 corner : corners) {
			along_u[corner] += (e1 * d2.y - e2 * d1.y) * sign;
			image_up[corner] += (e1 * d2.x - e2 * d1.x) * sign;
		}
	}
	for (Usize i = 0; i < count; ++i) {
		RHI::Vertex &v = data.vertices[first_vertex + i];
		const Vec3 t = along_u[i] - v.normals * Math::dot(v.normals, along_u[i]);
		const F32 length = Math::length(t);
		if (length <= 0.F) {
			continue;
		}
		v.tangent = Vec4(t / length, Math::dot(Math::cross(v.normals, t), image_up[i]) < 0.F ? -1.F : 1.F);
	}
}

}

NodeTransform make_node_transform(const aiMatrix4x4 &world) {
	NodeTransform transform{ .point = world, .direction = aiMatrix3x3(world), .normal = aiMatrix3x3(world) };
	const ai_real determinant = transform.direction.Determinant();
	if (determinant != 0.F) {
		transform.normal.Inverse().Transpose();
	}
	transform.mirrored = determinant < 0.F;
	return transform;
}

aiMatrix4x4 x_mirror() {
	aiMatrix4x4 mirror;
	aiMatrix4x4::Scaling(aiVector3D(-1.F, 1.F, 1.F), mirror);
	return mirror;
}

void append_mesh(const aiMesh &mesh, const NodeTransform &transform, MeshData &data) {
	const auto vertex_offset = static_cast<Uint32>(data.vertices.size());
	const auto index_offset = static_cast<Uint32>(data.indices.size());

	for (Uint32 j = 0; j < mesh.mNumVertices; j++) {
		data.vertices.push_back(to_vertex(mesh, j, transform));
	}
	for (Uint32 j = 0; j < mesh.mNumFaces; j++) {
		const aiFace &face = mesh.mFaces[j];
		for (Uint32 k = 0; k < face.mNumIndices; k++) {
			const Uint32 corner = transform.mirrored ? k : face.mNumIndices - 1 - k;
			data.indices.push_back(face.mIndices[corner] + vertex_offset);
		}
	}
	if (!mesh.HasTangentsAndBitangents() || !mesh.HasNormals()) {
		generate_tangents(data, vertex_offset, index_offset);
	}

	data.primitives.push_back({
		.first_index = index_offset,
		.first_vertex = vertex_offset,
		.index_count = static_cast<Uint32>(data.indices.size()) - index_offset,
		.vertex_count = mesh.mNumVertices,
	});
}

}
