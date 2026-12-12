#include "UI/Panels/StatusBar.h"

#include "Aquila/Foundation/Macros.h"
#include "Aquila/Foundation/Text/StringUtils.h"
#include "Aquila/UI/Widgets/Label.h"
#include "Aquila/UI/Widgets/ProgressBar.h"

namespace Editor {

using namespace Aquila;
using Aquila::SceneManagement::SceneStatistics;

namespace {

std::string selected_of_total(Uint64 selected, Uint64 total, bool has_selection) {
	if (!has_selection) {
		return Foundation::with_separators(total);
	}
	return Foundation::with_separators(selected) + " / " + Foundation::with_separators(total);
}

} // namespace

void StatusBar::build(UI::Core::View *layout_root) {
	m_root = layout_root->find_by_id("hud-status");
	if (m_root == nullptr) {
		AQUILA_LOG_ERROR("StatusBar: 'hud-status' not found in layout");
		return;
	}

	m_selection.label = layout_root->find_by_id<UI::Core::Label>("status-selection");
	m_loading = layout_root->find_by_id("status-loading");
	m_loading_text = layout_root->find_by_id<UI::Core::Label>("status-loading-text");
	m_loading_more = layout_root->find_by_id<UI::Core::Label>("status-loading-more");
	m_loading_bar = layout_root->find_by_id<UI::Core::ProgressBar>("status-loading-bar");
	m_objects.label = layout_root->find_by_id<UI::Core::Label>("stat-objects");
	m_lights.label = layout_root->find_by_id<UI::Core::Label>("stat-lights");
	m_vertices.label = layout_root->find_by_id<UI::Core::Label>("stat-vertices");
	m_triangles.label = layout_root->find_by_id<UI::Core::Label>("stat-triangles");
	set_visible(m_visible);
}

void StatusBar::update(const SceneStatistics &statistics, const std::string &selected_name) {
	const bool has_selection = statistics.selected_objects > 0;
	show(m_selection, has_selection ? selected_name : std::string("No selection"));
	show(m_objects, selected_of_total(statistics.selected_objects, statistics.objects, has_selection));
	show(m_lights, Foundation::with_separators(statistics.lights));
	show(m_vertices, selected_of_total(statistics.selected.vertices, statistics.total.vertices, has_selection));
	show(m_triangles, selected_of_total(statistics.selected.triangles, statistics.total.triangles, has_selection));
}

void StatusBar::update_loading(const LoadingState &loading) {
	if (m_loading != nullptr) {
		m_loading->set_class("hidden", loading.is_empty());
	}
	if (loading.is_empty()) {
		return;
	}

	const Usize others =
		(loading.roots.empty() ? 0 : loading.roots.size() - 1) + (loading.folder && !loading.roots.empty() ? 1 : 0);
	show_text(m_loading_more, others > 0 ? std::format("+{}", others) : std::string());
	if (!loading.roots.empty()) {
		const Assets::AssetProgress &first = loading.roots.front();
		show_text(m_loading_text,
				  std::format("{} {}", loading_verb(first), std::filesystem::path(first.key.path).filename().string()));
		show_fraction(m_loading_bar, first.fraction);
	} else {
		const Assets::FolderImportProgress &folder = *loading.folder;
		show_text(m_loading_text, std::format("Importing {} / {}", folder.done, folder.total));
		show_fraction(m_loading_bar,
					  folder.total > 0 ? static_cast<F32>(folder.done) / static_cast<F32>(folder.total) : 0.F);
	}
}

void StatusBar::set_visible(bool visible) {
	m_visible = visible;
	if (m_root != nullptr) {
		m_root->set_hidden(!visible);
	}
}

void StatusBar::show(Field &field, std::string text) {
	if (field.label == nullptr || field.text == text) {
		return;
	}
	field.text = text;
	field.label->set_text(std::move(text));
}

} // namespace Editor
