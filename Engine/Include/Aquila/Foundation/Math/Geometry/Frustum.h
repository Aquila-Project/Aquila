#ifndef AQUILA_GEOMETRY_FRUSTUM_H
#define AQUILA_GEOMETRY_FRUSTUM_H

#include "Aquila/Foundation/Math/Geometry/AABB.h"
#include "Aquila/Foundation/Math/Math.h"

namespace Aquila::Math::Geometry::Frustum {

/// What a view projection matrix sees, in Vulkan clip space (depth 0..1). Planes that come out empty, like the far
/// plane of an infinite projection, keep everything. A default one keeps everything.
class Frustum {
  public:
	Frustum() { m_planes.fill(K_KEEP_ALL); }

	explicit Frustum(const Mat4 &view_projection) {
		const auto row = [&view_projection](int index) {
			return Vec4(view_projection[0][index], view_projection[1][index], view_projection[2][index],
						view_projection[3][index]);
		};
		const Vec4 x = row(0);
		const Vec4 y = row(1);
		const Vec4 z = row(2);
		const Vec4 w = row(3);
		m_planes = { w + x, w - x, w + y, w - y, z, w - z };
		for (Vec4 &plane : m_planes) {
			const F32 length = Math::length(Vec3(plane));
			plane = length > 1.0e-6F ? plane / length : K_KEEP_ALL;
		}
	}

	/// Never false for a box that's partly inside. A box outside but near an edge or corner can still pass.
	[[nodiscard]] bool intersects(const AABB::AABB &box) const {
		const Vec3 center = box.center();
		const Vec3 extent = box.extent();
		for (const Vec4 &plane : m_planes) {
			const Vec3 normal(plane);
			if (Math::dot(normal, center) + plane.w < -Math::dot(Math::abs(normal), extent)) {
				return false;
			}
		}
		return true;
	}

  private:
	static constexpr Vec4 K_KEEP_ALL = Vec4(0.F, 0.F, 0.F, 1.F);

	std::array<Vec4, 6> m_planes{};
};

}

#endif
