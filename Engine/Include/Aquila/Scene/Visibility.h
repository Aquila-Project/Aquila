#ifndef AQUILA_SCENE_VISIBILITY_H
#define AQUILA_SCENE_VISIBILITY_H

#include <entt.h>

namespace Aquila::SceneManagement {

/// False when the entity or any of its parents is hidden.
[[nodiscard]] bool is_visible_in_hierarchy(const entt::registry &registry, entt::entity entity);

/// is_visible_in_hierarchy() for many entities: every entity on the way up is looked at once and remembered, so
/// siblings don't walk their shared parents again. Make one per pass over the scene, it doesn't see later changes to
/// visibility or parents.
class VisibilityCache {
  public:
	explicit VisibilityCache(const entt::registry &registry) : m_registry(registry) {}

	[[nodiscard]] bool is_visible(entt::entity entity);

  private:
	[[nodiscard]] bool is_visible(entt::entity entity, int depth);

	const entt::registry &m_registry;
	std::unordered_map<entt::entity, bool> m_known;
};
}

#endif
