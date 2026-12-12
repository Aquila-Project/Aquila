#pragma once

#include "Aquila/Foundation/Math/Math.h"

namespace Aquila::Math::Geometry::AABB {
struct AABB {
	Vec3 min;
	Vec3 max;

	[[nodiscard]] Vec3 center() const { return (min + max) * 0.5F; }
	/// Half the size, so the box is center() +- extent().
	[[nodiscard]] Vec3 extent() const { return (max - min) * 0.5F; }

	/// The axis aligned box around this one once `transform` turned, scaled and moved it. Bigger than the box
	/// itself when it's turned.
	[[nodiscard]] AABB transformed(const Mat4 &transform) const {
		const Vec3 half = extent();
		const Vec3 moved_center = Vec3(transform * Vec4(center(), 1.F));
		const Vec3 moved_extent = (Math::abs(Vec3(transform[0])) * half.x) + (Math::abs(Vec3(transform[1])) * half.y) +
			(Math::abs(Vec3(transform[2])) * half.z);
		return { .min = moved_center - moved_extent, .max = moved_center + moved_extent };
	}
};
} // namespace Aquila::Math::Geometry::AABB
