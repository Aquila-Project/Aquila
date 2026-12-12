#include "UI/Inspector/Model/ModelContent.h"

#include "Aquila/Assets/AssetLibrary.h"
#include "Aquila/Foundation/FrameScheduler.h"
#include "Aquila/Scene/Components/ModelComponent.h"
#include "Aquila/UI/Widgets/Label.h"
#include "Aquila/UI/Widgets/PropertyGrid.h"
#include "UI/Panels/LoadingBox.h"

namespace Editor {

using namespace Aquila;
using Aquila::SceneManagement::Components::ModelComponent;

ModelContent::ModelContent(SceneManagement::Entity entity, EditorContext &) : m_entity(entity) {}

void ModelContent::build_below(UI::Core::PropertyGrid &grid) {
	m_grid = &grid;
	m_status = grid.add_row<UI::Core::Label>("Status", std::string{});
	show_status();
	m_poll = Foundation::FrameScheduler::get()->add_poll([this] {
		if (m_revision != Assets::AssetLibrary::get()->get_revision()) {
			show_status();
		}
	});
}

void ModelContent::refresh() {
	show_status();
}

void ModelContent::show_status() {
	if (m_status == nullptr || m_grid == nullptr || !m_entity.exists()) {
		return;
	}
	const Assets::AssetLibrary &library = *Assets::AssetLibrary::get();
	m_revision = library.get_revision();
	const auto *component = m_entity.try_get_component<ModelComponent>();
	if (component == nullptr) {
		return;
	}

	const bool failed = component->model.has_failed();
	if (failed != m_failed) {
		m_failed = failed;
		if (failed) {
			m_grid->set_message(*m_status, UI::Core::MessageKind::Error, "Doesn't import, see the console");
		} else {
			m_grid->clear_message(*m_status);
		}
	}

	if (component->model.is_empty()) {
		m_status->set_text("No file");
	} else if (failed) {
		m_status->set_text("Failed");
	} else if (library.is_complete(component->model.get_key())) {
		m_status->set_text("Loaded");
	} else {
		const Assets::AssetProgress progress = library.get_progress(component->model.get_key());
		std::string text = std::format("{} {}%", loading_verb(progress), static_cast<int>(progress.fraction * 100.F));
		for (const Assets::AssetCount &count : progress.counts) {
			if (count.done < count.total) {
				text += std::format(", {} {} / {}", count.label, count.done, count.total);
			}
		}
		m_status->set_text(std::move(text));
	}
}

}
