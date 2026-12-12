#ifndef AQUILA_ASSETS_ASSET_ENTRY_H
#define AQUILA_ASSETS_ASSET_ENTRY_H

#include "Aquila/Assets/AssetKey.h"

namespace Aquila::Assets {

enum class AssetState : Uint8 { Loading, Ready, Failed };

/// One asset's shared state. AssetLibrary and every AssetRef to the asset point at the same entry, so a reload is
/// seen by everyone at once. Only AssetLibrary changes it, on the main thread.
struct AssetEntry {
	AssetKey key;
	AssetState state = AssetState::Loading;
	/// Null until it's ready. A reload replaces it, a failed reload keeps the old one.
	Ref<void> value;
};

}

#endif
