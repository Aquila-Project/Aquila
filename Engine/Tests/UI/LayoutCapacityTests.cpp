#include <doctest.h>

#include "CanvasTestSupport.h"

#include "Aquila/UI/Core/Canvas.h"
#include "Aquila/UI/Core/View.h"

using namespace Aquila::UI::Core;
using Aquila::UI::StyleLength;
using Aquila::UI::StyleProperties;

namespace {

constexpr int K_VIEWS = 9000;

View *add_list(View &root, int count) {
	View *list = root.add_child<View>();
	StyleProperties style;
	style.width = StyleLength::pixel(1.F);
	style.height = StyleLength::pixel(1.F);
	for (int i = 0; i < count; ++i) {
		list->add_child<View>()->set_style(style);
	}
	return list;
}

bool every_child_laid_out(const View &list) {
	return std::ranges::all_of(list.get_children(), [](const auto &child) {
		const Rect rect = child->get_layout_rect();
		return rect.size.x == 1.F && rect.size.y == 1.F;
	});
}

}

TEST_SUITE("Layout capacity") {
	TEST_CASE("a canvas whose views are all replaced at once still lays out the new ones, and keeps doing so") {
		CanvasSingletonsScope singletons;
		Canvas canvas(200, 200);
		View *first = add_list(*canvas.get_root(), K_VIEWS);
		canvas.compute();
		REQUIRE(every_child_laid_out(*first));

		canvas.get_root()->remove_child(first);
		View *second = add_list(*canvas.get_root(), K_VIEWS);
		canvas.compute();
		CHECK(every_child_laid_out(*second));

		auto late_view = std::make_unique<View>();
		StyleProperties style;
		style.width = StyleLength::pixel(1.F);
		style.height = StyleLength::pixel(1.F);
		late_view->set_style(style);
		View *late = second->add_child(std::move(late_view));
		late->invalidate_layout();
		canvas.compute();
		CHECK(late->get_layout_rect().size.x == 1.F);
	}
}
