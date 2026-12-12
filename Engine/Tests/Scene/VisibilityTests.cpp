#include <doctest.h>

#include "Aquila/Scene/Components/MetadataComponent.h"
#include "Aquila/Scene/EntityManager.h"
#include "Aquila/Scene/Scene.h"
#include "Aquila/Scene/Visibility.h"

using namespace Aquila;
using namespace Aquila::SceneManagement;
using Aquila::SceneManagement::Components::MetadataComponent;

namespace {

void hide(Entity entity) {
	entity.get_component<MetadataComponent>().set_visible(false);
}

}

TEST_SUITE("Visibility") {
	TEST_CASE("the cache answers like is_visible_in_hierarchy, whichever entity is asked first") {
		Scene scene("Test");
		EntityManager &entities = *scene.get_entity_manager();
		Entity root = entities.create_entity("Root");
		Entity hidden = entities.create_entity("Hidden");
		Entity below_hidden = entities.create_entity("Below Hidden");
		Entity deep = entities.create_entity("Deep");
		Entity shown = entities.create_entity("Shown");
		Entity hidden_leaf = entities.create_entity("Hidden Leaf");
		Entity loose = entities.create_entity("Loose");
		entities.add_child(root, hidden);
		entities.add_child(hidden, below_hidden);
		entities.add_child(below_hidden, deep);
		entities.add_child(root, shown);
		entities.add_child(shown, hidden_leaf);
		hide(hidden);
		hide(hidden_leaf);

		const std::vector<Entity> all = { root, hidden, below_hidden, deep, shown, hidden_leaf, loose };
		const auto expected = [&](Entity entity) {
			return is_visible_in_hierarchy(scene.get_registry(), entity.get_handle());
		};

		SUBCASE("parents first") {
			VisibilityCache cache(scene.get_registry());
			for (Entity entity : all) {
				CHECK(cache.is_visible(entity.get_handle()) == expected(entity));
			}
		}
		SUBCASE("children first") {
			VisibilityCache cache(scene.get_registry());
			for (auto it = all.rbegin(); it != all.rend(); ++it) {
				CHECK(cache.is_visible(it->get_handle()) == expected(*it));
			}
		}
		SUBCASE("asked twice") {
			VisibilityCache cache(scene.get_registry());
			CHECK_FALSE(cache.is_visible(deep.get_handle()));
			CHECK_FALSE(cache.is_visible(deep.get_handle()));
			CHECK_FALSE(cache.is_visible(below_hidden.get_handle()));
			CHECK(cache.is_visible(root.get_handle()));
			CHECK(cache.is_visible(shown.get_handle()));
		}

		CHECK(expected(root));
		CHECK_FALSE(expected(deep));
		CHECK_FALSE(expected(hidden_leaf));
		CHECK(expected(loose));
	}

	TEST_CASE("a null entity gets the same answer as from is_visible_in_hierarchy") {
		Scene scene("Test");
		VisibilityCache cache(scene.get_registry());
		CHECK(cache.is_visible(entt::null) == is_visible_in_hierarchy(scene.get_registry(), entt::null));
	}
}
