#include <doctest.h>

#include "Aquila/Foundation/Math/Geometry/Frustum.h"

using Aquila::Math::Geometry::AABB::AABB;
using Aquila::Math::Geometry::Frustum::Frustum;

namespace {

Mat4 camera_at_origin_looking_forward(F32 far_plane) {
	const Mat4 projection = Aquila::Math::perspective_vulkan(Aquila::Math::radians(90.F), 1.F, 0.1F, far_plane);
	return projection * Aquila::Math::look_in_direction(Vec3(0.F), Vec3(0.F, 0.F, 1.F), Vec3(0.F, 1.F, 0.F));
}

AABB box_around(const Vec3 &center, const Vec3 &half_size) {
	return { .min = center - half_size, .max = center + half_size };
}

AABB unit_box_at(const Vec3 &position) {
	return box_around(position, Vec3(0.5F));
}

}

TEST_SUITE("Frustum") {
	TEST_CASE("boxes in front of a camera are inside, boxes behind, beside or past the far plane aren't") {
		const Frustum frustum(camera_at_origin_looking_forward(100.F));

		CHECK(frustum.intersects(unit_box_at(Vec3(0.F, 0.F, 10.F))));
		CHECK_FALSE(frustum.intersects(unit_box_at(Vec3(0.F, 0.F, -10.F))));
		CHECK_FALSE(frustum.intersects(unit_box_at(Vec3(30.F, 0.F, 10.F))));
		CHECK_FALSE(frustum.intersects(unit_box_at(Vec3(0.F, -30.F, 10.F))));
		CHECK_FALSE(frustum.intersects(unit_box_at(Vec3(0.F, 0.F, 200.F))));
	}

	TEST_CASE("a box poking into the view from outside counts as inside") {
		const Frustum frustum(camera_at_origin_looking_forward(100.F));

		CHECK(frustum.intersects(unit_box_at(Vec3(10.4F, 0.F, 10.F))));
		CHECK(frustum.intersects(unit_box_at(Vec3(0.F, 0.F, 100.4F))));
		CHECK(frustum.intersects(unit_box_at(Vec3(0.F, 0.F, -0.3F))));
	}

	TEST_CASE("the box turns and scales with its model matrix") {
		const Frustum frustum(camera_at_origin_looking_forward(100.F));
		const Mat4 placed = glm::translate(Mat4(1.F), Vec3(0.F, 0.F, -5.F));

		const AABB short_plank = box_around(Vec3(0.F), Vec3(0.5F, 0.5F, 2.F)).transformed(placed);
		CHECK_FALSE(frustum.intersects(short_plank));

		const Mat4 stretched = glm::scale(placed, Vec3(1.F, 1.F, 4.F));
		const AABB long_plank = box_around(Vec3(0.F), Vec3(0.5F, 0.5F, 2.F)).transformed(stretched);
		CHECK(frustum.intersects(long_plank));

		const Mat4 turned = glm::rotate(placed, Aquila::Math::radians(90.F), Vec3(0.F, 1.F, 0.F));
		const AABB turned_plank = box_around(Vec3(0.F), Vec3(0.5F, 0.5F, 8.F)).transformed(turned);
		CHECK_FALSE(frustum.intersects(turned_plank));
	}

	TEST_CASE("a box off its own origin keeps that offset when it moves") {
		const Frustum frustum(camera_at_origin_looking_forward(100.F));
		const AABB off_center = box_around(Vec3(0.F, 0.F, 5.F), Vec3(0.5F));
		CHECK(frustum.intersects(off_center.transformed(glm::translate(Mat4(1.F), Vec3(0.F, 0.F, 5.F)))));
		CHECK_FALSE(frustum.intersects(off_center.transformed(glm::translate(Mat4(1.F), Vec3(0.F, 0.F, -15.F)))));
	}

	TEST_CASE("an infinite far plane lets everything in front through") {
		const Mat4 projection = Aquila::Math::infinite_perspective_vulkan(Aquila::Math::radians(90.F), 1.F, 0.1F);
		const Frustum frustum(projection *
							  Aquila::Math::look_in_direction(Vec3(0.F), Vec3(0.F, 0.F, 1.F), Vec3(0.F, 1.F, 0.F)));

		CHECK(frustum.intersects(unit_box_at(Vec3(0.F, 0.F, 100000.F))));
		CHECK_FALSE(frustum.intersects(unit_box_at(Vec3(0.F, 0.F, -10.F))));
	}

	TEST_CASE("an orthographic light view keeps what's in its box") {
		const Mat4 projection = Aquila::Math::ortho_vulkan(-10.F, 10.F, -10.F, 10.F, 0.F, 50.F);
		const Mat4 view =
			Aquila::Math::look_in_direction(Vec3(0.F, 20.F, 0.F), Vec3(0.F, -1.F, 0.F), Vec3(0.F, 0.F, 1.F));
		const Frustum frustum(projection * view);

		CHECK(frustum.intersects(unit_box_at(Vec3(5.F, 0.F, 5.F))));
		CHECK_FALSE(frustum.intersects(unit_box_at(Vec3(15.F, 0.F, 0.F))));
		CHECK_FALSE(frustum.intersects(unit_box_at(Vec3(0.F, 25.F, 0.F))));
		CHECK_FALSE(frustum.intersects(unit_box_at(Vec3(0.F, -40.F, 0.F))));
	}

	TEST_CASE("a default frustum keeps everything") {
		const Frustum everything;
		CHECK(everything.intersects(unit_box_at(Vec3(1.0e6F, -1.0e6F, 3.F))));
	}
}
