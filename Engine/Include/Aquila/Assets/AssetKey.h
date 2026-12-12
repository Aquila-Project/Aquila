#ifndef AQUILA_ASSETS_ASSET_KEY_H
#define AQUILA_ASSETS_ASSET_KEY_H

#include "Aquila/Foundation/PrimitiveTypes.h"

namespace Aquila::Assets {

/// What names an asset. `type` is a registered AssetType id, `path` a VFS path (a generator id for generated types)
/// and `variant` tells apart the assets one file makes: "srgb" or "linear" for a texture, a part index for a model
/// part. Empty = made in code, not loaded from anywhere.
struct AssetKey {
	std::string type;
	std::string path;
	std::string variant;

	[[nodiscard]] bool is_empty() const { return type.empty(); }
	/// "texture /project/Content/brick.png (srgb)", for logs.
	[[nodiscard]] std::string describe() const {
		return variant.empty() ? std::format("{} {}", type, path) : std::format("{} {} ({})", type, path, variant);
	}

	auto operator<=>(const AssetKey &) const = default;
};

}

#endif
