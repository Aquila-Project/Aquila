#include "Aquila/Scene/Visibility.h"

#include "Aquila/Scene/Components/MetadataComponent.h"
#include "Aquila/Scene/Components/SceneNodeComponent.h"

namespace Aquila::SceneManagement {

namespace {

constexpr int K_MAX_DEPTH = 64;

bool is_hidden(const entt::registry &registry, entt::entity entity) {
	const auto *metadata = registry.try_get<Components::MetadataComponent>(entity);
	return metadata != nullptr && !metadata->is_visible();
}

entt::entity parent_of(const entt::registry &registry, entt::entity entity) {
	const auto *node = registry.try_get<Components::SceneNodeComponent>(entity);
	return node != nullptr && !node->parent.is_null() ? static_cast<entt::entity>(node->parent) : entt::null;
}

}

bool is_visible_in_hierarchy(const entt::registry &registry, entt::entity entity) {
	for (int depth = 0; depth < K_MAX_DEPTH && registry.valid(entity); ++depth) {
		if (is_hidden(registry, entity)) {
			return false;
		}
		entity = parent_of(registry, entity);
	}
	return true;
}

bool VisibilityCache::is_visible(entt::entity entity) {
	return is_visible(entity, 0);
}

bool VisibilityCache::is_visible(entt::entity entity, int depth) {
	if (depth >= K_MAX_DEPTH || !m_registry.valid(entity)) {
		return true;
	}
	if (const auto known = m_known.find(entity); known != m_known.end()) {
		return known->second;
	}
	const bool visible = !is_hidden(m_registry, entity) && is_visible(parent_of(m_registry, entity), depth + 1);
	m_known.emplace(entity, visible);
	return visible;
}
}
