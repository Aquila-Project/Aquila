#include "Aquila/Graphics/Assets/GraphicsAssets.h"

#include "Aquila/Assets/AssetLibrary.h"
#include "Aquila/Graphics/Material/MaterialData.h"
#include "Assets/AssetTypes.h"

namespace Aquila::Graphics {

Assets::AssetKey texture_key(std::string path, bool srgb) {
	return { .type = std::string(TEXTURE_ASSET), .path = std::move(path), .variant = srgb ? "srgb" : "linear" };
}

Assets::AssetKey material_key(std::string path) {
	return { .type = std::string(MATERIAL_ASSET), .path = std::move(path), .variant = {} };
}

Assets::AssetKey model_key(std::string path) {
	return { .type = std::string(MODEL_ASSET), .path = std::move(path), .variant = {} };
}

Assets::AssetKey model_material_key(std::string path, Option<Uint32> index) {
	return { .type = std::string(MODEL_MATERIAL_ASSET),
			 .path = std::move(path),
			 .variant = index ? std::to_string(*index) : std::string("default") };
}

std::vector<Assets::AssetKey> texture_keys_of(const MaterialData &data) {
	std::vector<Assets::AssetKey> keys;
	for (const auto &[name, value] : data.values) {
		if (const auto *texture = std::get_if<TextureReference>(&value); texture != nullptr && !texture->path.empty()) {
			keys.push_back(texture_key(texture->path, is_srgb_texture_name(name)));
		}
	}
	return keys;
}

Option<ModelSummary> read_model_summary(const std::string &path) {
	const Option<nlohmann::ordered_json> json = Assets::AssetLibrary::get()->read_summary(model_key(path));
	if (!json || !json->is_object()) {
		return std::nullopt;
	}
	return ModelSummary{
		.nodes = json->value("nodes", 0U),
		.instances = json->value("parts", 0U),
		.materials = json->value("materials", 0U),
		.textures = json->value("textures", 0U),
		.vertices = json->value("vertices", Uint64{ 0 }),
		.triangles = json->value("triangles", Uint64{ 0 }),
	};
}

std::vector<Foundation::Registration> add_graphics_asset_types(Assets::AssetLibrary &library, GFX::GfxContext *ctx) {
	std::vector<Foundation::Registration> registrations;
	registrations.push_back(library.add_type(model_asset_type()));
	registrations.push_back(library.add_type(model_part_asset_type()));
	registrations.push_back(library.add_type(mesh_asset_type()));
	registrations.push_back(library.add_type(procedural_mesh_asset_type()));
	if (ctx != nullptr) {
		registrations.push_back(library.add_type(texture_asset_type(*ctx)));
		registrations.push_back(library.add_type(material_asset_type(*ctx)));
		registrations.push_back(library.add_type(model_material_asset_type(*ctx)));
	}
	return registrations;
}

}
