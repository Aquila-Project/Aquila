#ifndef AQUILA_ASSETS_ASSET_REF_H
#define AQUILA_ASSETS_ASSET_REF_H

#include "Aquila/Assets/AssetEntry.h"

namespace Aquila::Assets {

/// A handle to an asset, from AssetLibrary::load(). Empty while the asset loads, then it holds the asset, and after a
/// reload the new one: keep the handle, call get() when you need the asset. Copies share the asset. Main thread only.
///
/// `T` must be what the asset's type makes (each type's key helpers return the right handle).
template <typename T> class AssetRef {
  public:
	AssetRef() = default;
	explicit AssetRef(Ref<AssetEntry> entry) : m_entry(std::move(entry)) {}

	/// Something made in code instead of loaded: ready right away, no key, never reloaded.
	[[nodiscard]] static AssetRef from_value(Ref<T> value) {
		if (!value) {
			return {};
		}
		return AssetRef(std::make_shared<AssetEntry>(
			AssetEntry{ .key = {}, .state = AssetState::Ready, .value = std::move(value) }));
	}

	/// Null while it loads, when it failed, and for an empty handle.
	[[nodiscard]] Ref<T> get() const { return m_entry ? std::static_pointer_cast<T>(m_entry->value) : nullptr; }
	[[nodiscard]] bool is_ready() const { return m_entry && m_entry->state == AssetState::Ready; }
	[[nodiscard]] bool is_loading() const { return m_entry && m_entry->state == AssetState::Loading; }
	[[nodiscard]] bool has_failed() const { return m_entry && m_entry->state == AssetState::Failed; }
	/// No asset at all, not even one loading.
	[[nodiscard]] bool is_empty() const { return m_entry == nullptr; }
	/// Empty for an empty handle and for one made with from_value().
	[[nodiscard]] const AssetKey &get_key() const {
		static const AssetKey K_NONE;
		return m_entry ? m_entry->key : K_NONE;
	}

	bool operator==(const AssetRef &) const = default;

  private:
	Ref<AssetEntry> m_entry;
};

}

#endif
