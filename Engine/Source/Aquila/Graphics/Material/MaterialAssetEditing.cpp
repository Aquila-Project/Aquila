#include "Aquila/Graphics/Material/MaterialAssetEditing.h"

#include "Aquila/Assets/AssetLibrary.h"
#include "Aquila/Graphics/Assets/GraphicsAssets.h"
#include "Aquila/Graphics/Material/MaterialFactory.h"

namespace Aquila::Graphics {

Ref<Material> build_material_asset(GFX::GfxContext &ctx, const std::string &path, const MaterialData &data) {
	Ref<Material> material = MaterialFactory::get()->create_with_fallback(ctx, data);
	if (material) {
		material->set_asset_path(path);
		material->name = std::filesystem::path(path).stem().string();
	}
	return material;
}

Ref<Material> edit_material_asset(GFX::GfxContext &ctx, const std::string &path, const MaterialData &data) {
	auto *library = Assets::AssetLibrary::get();
	const Assets::AssetKey key = material_key(path);
	Ref<Material> material = library->load_now<Material>(key).get();
	save_material_file(path, data);

	const bool same_pipeline = material && material->get_data().shader == data.shader &&
		material->get_data().double_sided == data.double_sided && material->get_data().blend_mode == data.blend_mode;
	if (same_pipeline) {
		if (material->get_data() != data) {
			material->apply(data);
		}
		library->saved(key);
		return material;
	}
	material = build_material_asset(ctx, path, data);
	library->replace(key, material);
	return material;
}

}
