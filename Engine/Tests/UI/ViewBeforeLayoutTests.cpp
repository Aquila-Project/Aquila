#include <doctest.h>

#include "GpuTestSupport.h"

#include "Aquila/UI/Core/TextureCache.h"
#include "Aquila/UI/Core/View.h"

using Aquila::UI::Core::TextureCache;
using Aquila::UI::Core::View;

TEST_SUITE("View before layout") {
	TEST_CASE("a view that hasn't been laid out yet sits at the origin with no size") {
		alignas(View) std::array<std::byte, sizeof(View)> storage{};
		std::memset(storage.data(), 0xFF, storage.size());
		auto *view = new (storage.data()) View();

		const Rect rect = view->get_absolute_rect();
		CHECK(rect.position.x == 0.F);
		CHECK(rect.position.y == 0.F);
		CHECK(rect.size.x == 0.F);
		CHECK(rect.size.y == 0.F);

		view->~View();
	}

	TEST_CASE("an icon asked for at a size that isn't a number comes back as it is") {
		TextureCache textures(*test_gpu().ctx);
		Aquila::GFX::GfxTexture *icon = textures.load("/resources/Engine/UI/Icons/eye.svg");
		REQUIRE(icon != nullptr);

		const F32 nan = std::numeric_limits<F32>::quiet_NaN();
		CHECK(TextureCache::resolve_for_size(icon, Vec2(nan, nan)) == icon);
		CHECK(TextureCache::resolve_for_size(icon, Vec2(nan, 16.F)) == icon);
		CHECK(TextureCache::resolve_for_size(icon, Vec2(0.F, 0.F)) == icon);
	}
}
