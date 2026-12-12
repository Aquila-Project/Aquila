#include "UI/Inspector/Mesh/MeshAssetContent.h"

#include "Aquila/Foundation/FrameScheduler.h"
#include "Aquila/Foundation/Text/StringUtils.h"
#include "Aquila/Graphics/Assets/GraphicsAssets.h"
#include "Aquila/UI/Widgets/Label.h"
#include "Aquila/UI/Widgets/PropertyGrid.h"
#include "UI/Inspector/Common/AssetInspectable.h"

namespace Editor {

using namespace Aquila;

MeshAssetContent::MeshAssetContent(std::string path) : m_path(std::move(path)) {}

MeshAssetContent::~MeshAssetContent() = default;

void MeshAssetContent::build_below(UI::Core::PropertyGrid &grid) {
	m_parts = grid.add_row<UI::Core::Label>("Parts", std::string("-"));
	m_materials = grid.add_row<UI::Core::Label>("Materials", std::string("-"));
	m_textures = grid.add_row<UI::Core::Label>("Textures", std::string("-"));
	m_vertices = grid.add_row<UI::Core::Label>("Vertices", std::string("-"));
	m_triangles = grid.add_row<UI::Core::Label>("Triangles", std::string("-"));
	if (!show_summary()) {
		m_poll = Foundation::FrameScheduler::get()->add_poll([this] {
			if (show_summary()) {
				m_poll.reset();
			}
		});
	}
}

bool MeshAssetContent::show_summary() {
	const Option<Graphics::ModelSummary> summary = Graphics::read_model_summary(m_path);
	if (!summary) {
		return false;
	}
	m_parts->set_text(Foundation::with_separators(summary->instances));
	m_materials->set_text(Foundation::with_separators(summary->materials));
	m_textures->set_text(Foundation::with_separators(summary->textures));
	m_vertices->set_text(Foundation::with_separators(summary->vertices));
	m_triangles->set_text(Foundation::with_separators(summary->triangles));
	return true;
}

Option<UI::Core::Inspectable> inspect_mesh_asset(const std::string &path, EditorContext &context) {
	UI::Core::InspectorSection model;
	model.id = "model";
	model.title = "Model";
	model.icon = asset_icon(path, context);
	model.content = std::make_unique<MeshAssetContent>(path);

	std::vector<UI::Core::InspectorSection> sections;
	sections.push_back(std::move(model));
	return make_asset_inspectable(path, context, std::move(sections));
}

}
