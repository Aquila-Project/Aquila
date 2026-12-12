#include "Aquila/Graphics/Resources/MeshTangents.h"

#include "Aquila/Foundation/Math/Math.h"

namespace Aquila::Graphics::Resources {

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
