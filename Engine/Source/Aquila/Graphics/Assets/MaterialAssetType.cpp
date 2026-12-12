#include "Assets/AssetTypes.h"

#include "Aquila/Foundation/Macros.h"
#include "Aquila/Graphics/Assets/GraphicsAssets.h"
#include "Aquila/Graphics/Material/MaterialAssetEditing.h"
#include "Aquila/Graphics/Material/MaterialFactory.h"
#include "Aquila/Graphics/Resources/MeshImporter.h"

namespace Aquila::Graphics {

namespace {

Ref<void> read_material(const Assets::AssetKey &key, std::span<const Uint8> bytes) {
	Option<MaterialData> data =
		parse_material_file(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()));
	if (!data) {
		AQUILA_LOG_WARNING("Material: '{}' is not valid JSON", key.path);
		return nullptr;
	}
	return std::make_shared<MaterialData>(std::move(*data));
}

std::vector<Assets::AssetKey> textures_of_material(const Assets::AssetKey &, const Ref<void> &value) {
	return texture_keys_of(std::static_pointer_cast<Material>(value)->get_data());
}

Option<MaterialData> model_material_data(const Assets::AssetKey &key, const Resources::Model &model) {
	if (key.variant == "default") {
		return MaterialData{};
	}
	Uint32 index = 0;
	const char *end = key.variant.data() + key.variant.size();
	if (key.variant.empty() || std::from_chars(key.variant.data(), end, index).ptr != end ||
		index >= model.materials.size()) {
		AQUILA_LOG_ERROR("Model: {} has no material {}", key.path, key.variant);
		return std::nullopt;
	}
	return model.materials[index].data;
}

}

Assets::AssetType material_asset_type(GFX::GfxContext &ctx) {
	return {
		.id = std::string(MATERIAL_ASSET),
		.version = 1,
		.extensions = {},
		.default_variant = {},
		.label = "Materials",
		.import = {},
		.read = read_material,
		.finish = [&ctx](const Assets::AssetKey &key, const Ref<void> &value) -> Ref<void> {
			return build_material_asset(ctx, key.path, *std::static_pointer_cast<MaterialData>(value));
		},
		.summarize = {},
		.generated = false,
		.parent = {},
		.extract = {},
		.needs = textures_of_material,
	};
}

Assets::AssetType model_material_asset_type(GFX::GfxContext &ctx) {
	return {
		.id = std::string(MODEL_MATERIAL_ASSET),
		.version = 1,
		.extensions = {},
		.default_variant = {},
		.label = "Materials",
		.import = {},
		.read = {},
		.finish = {},
		.summarize = {},
		.generated = false,
		.parent = std::string(MODEL_ASSET),
		.extract = [&ctx](const Assets::AssetKey &key, const Ref<void> &parent) -> Ref<void> {
			const Option<MaterialData> data =
				model_material_data(key, *std::static_pointer_cast<Resources::Model>(parent));
			return data ? MaterialFactory::get()->create_with_fallback(ctx, *data) : nullptr;
		},
		.needs = textures_of_material,
	};
}

}
