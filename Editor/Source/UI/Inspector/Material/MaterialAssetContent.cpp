#include "UI/Inspector/Material/MaterialAssetContent.h"

#include "Aquila/Assets/AssetLibrary.h"
#include "Aquila/Graphics/Assets/GraphicsAssets.h"
#include "Aquila/Graphics/Material/MaterialAssetEditing.h"
#include "Aquila/UI/Widgets/PropertyGrid.h"
#include "Core/EditorContext.h"
#include "UI/Inspector/Common/AssetInspectable.h"
#include "UI/Inspector/Common/ThumbnailContent.h"
#include "UI/Inspector/Material/MaterialEditorRows.h"

namespace Editor {

using Aquila::Assets::AssetLibrary;

MaterialAssetContent::MaterialAssetContent(std::string path, EditorContext &context)
	: m_path(std::move(path)), m_context(context) {}

MaterialAssetContent::~MaterialAssetContent() = default;

void MaterialAssetContent::build_below(Aquila::UI::Core::PropertyGrid &grid) {
	m_rows = std::make_unique<MaterialEditorRows>(grid, &m_context.engine().get_context());
	show_material();
}

void MaterialAssetContent::refresh() {
	if (m_rows != nullptr) {
		m_rows->refresh();
	}
}

void MaterialAssetContent::show_material() {
	Aquila::GFX::GfxContext &gfx = m_context.engine().get_context();
	m_rows->show(
		AssetLibrary::get()->load_now<Aquila::Graphics::Material>(Aquila::Graphics::material_key(m_path)).get(),
		[this, &gfx](const Aquila::Graphics::MaterialData &data, bool needs_rebuild) {
			Aquila::Graphics::edit_material_asset(gfx, m_path, data);
			if (needs_rebuild) {
				show_material();
			}
		});
}

Option<Aquila::UI::Core::Inspectable> inspect_material_asset(const std::string &path, EditorContext &context) {
	if (AssetLibrary::get()->load_now<Aquila::Graphics::Material>(Aquila::Graphics::material_key(path)).get() ==
		nullptr) {
		return std::nullopt;
	}

	Aquila::UI::Core::InspectorSection preview;
	preview.id = "preview";
	preview.content = std::make_unique<ThumbnailContent>(path, context);

	Aquila::UI::Core::InspectorSection material;
	material.id = "material";
	material.title = "Material";
	material.icon = asset_icon(path, context);
	material.content = std::make_unique<MaterialAssetContent>(path, context);

	std::vector<Aquila::UI::Core::InspectorSection> sections;
	sections.push_back(std::move(preview));
	sections.push_back(std::move(material));
	return make_asset_inspectable(path, context, std::move(sections));
}

}
