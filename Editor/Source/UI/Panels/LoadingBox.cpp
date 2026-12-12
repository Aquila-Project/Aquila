#include "UI/Panels/LoadingBox.h"

#include "Aquila/Foundation/FrameScheduler.h"
#include "Aquila/UI/Widgets/Image.h"
#include "Aquila/UI/Widgets/Label.h"
#include "Aquila/UI/Widgets/ProgressBar.h"

namespace Editor {

using namespace Aquila;
using Aquila::Assets::AssetProgress;
using Aquila::Assets::FolderImportProgress;

namespace {

constexpr Usize K_MAX_ROWS = 8;

std::string file_name(const std::string &path) {
	const std::string name = std::filesystem::path(path).filename().string();
	return name.empty() ? path : name;
}

std::string percent_of(F32 fraction) {
	return std::format("{}%", static_cast<int>(fraction * 100.F));
}

std::string counts_of(const AssetProgress &progress) {
	if (progress.reading) {
		return progress.importing ? std::string("Importing the file") : std::string("Reading the import");
	}
	std::string text;
	for (const Assets::AssetCount &count : progress.counts) {
		text += std::format("{}{} {} / {}", text.empty() ? "" : ",  ", count.label, count.done, count.total);
	}
	return text;
}

}

std::string_view loading_verb(const AssetProgress &progress) {
	if (progress.importing) {
		return "Importing";
	}
	return progress.reading ? "Reading" : "Loading";
}

void show_text(UI::Core::Label *label, std::string text) {
	if (label == nullptr) {
		return;
	}
	label->set_class("hidden", text.empty());
	label->set_text(std::move(text));
}

void show_fraction(UI::Core::ProgressBar *bar, F32 fraction) {
	if (bar != nullptr && std::abs(bar->get_value() - fraction) >= 0.005F) {
		bar->set_value(fraction);
	}
}

void LoadingBox::build(UI::Core::View &layout_root, RowFactory create_row, IconLookup icon_of) {
	m_modal = layout_root.find_by_id("loading-modal");
	m_title = layout_root.find_by_id<UI::Core::Label>("loading-title");
	m_rows = layout_root.find_by_id("loading-rows");
	m_more = layout_root.find_by_id<UI::Core::Label>("loading-more");
	m_folder = layout_root.find_by_id("loading-folder");
	m_folder_name = layout_root.find_by_id<UI::Core::Label>("loading-folder-name");
	m_folder_count = layout_root.find_by_id<UI::Core::Label>("loading-folder-count");
	m_folder_current = layout_root.find_by_id<UI::Core::Label>("loading-folder-current");
	m_folder_bar = layout_root.find_by_id<UI::Core::ProgressBar>("loading-folder-bar");
	m_create_row = std::move(create_row);
	m_icon_of = std::move(icon_of);
	if (m_modal == nullptr || m_rows == nullptr) {
		AQUILA_LOG_ERROR("LoadingBox: 'loading-modal' or 'loading-rows' not found in layout");
	}
}

void LoadingBox::update(const LoadingState &state) {
	if (m_modal == nullptr || m_rows == nullptr) {
		return;
	}
	if (state.is_empty()) {
		m_loading_since.reset();
		m_wake_requested = false;
		set_visible(false);
		return;
	}

	const Foundation::TimePoint current = Foundation::now();
	if (!m_loading_since) {
		m_loading_since = current;
	}
	const F64 waited = Foundation::elapsed_seconds(*m_loading_since, current);
	if (!m_visible && waited < K_DELAY) {
		if (!m_wake_requested) {
			m_wake_requested = true;
			Foundation::FrameScheduler::get()->request_frame_in(K_DELAY - waited);
		}
		return;
	}
	set_visible(true);
	fill_rows(state);
}

void LoadingBox::set_visible(bool visible) {
	if (m_visible == visible) {
		return;
	}
	m_visible = visible;
	m_modal->set_class("hidden", !visible);
}

void LoadingBox::fill_rows(const LoadingState &state) {
	const Usize shown = std::min(state.roots.size(), K_MAX_ROWS);
	const bool same = m_row_views.size() == shown &&
		std::ranges::equal(m_row_views, state.roots | std::views::take(shown), {}, &Row::key, &AssetProgress::key);
	if (!same) {
		rebuild(state.roots);
	}
	for (Usize i = 0; i < m_row_views.size(); ++i) {
		fill(m_row_views[i], state.roots[i]);
	}

	const Usize roots = state.roots.size();
	show_text(m_title,
			  roots == 0	   ? std::string("Importing assets")
				  : roots == 1 ? std::string("Loading 1 asset")
							   : std::format("Loading {} assets", roots));
	show_text(m_more, roots > shown ? std::format("and {} more", roots - shown) : std::string());
	fill_folder(state.folder);
}

void LoadingBox::rebuild(const std::vector<AssetProgress> &roots) {
	m_rows->clear_children();
	m_row_views.clear();
	for (const AssetProgress &progress : roots | std::views::take(K_MAX_ROWS)) {
		UI::Core::View *row = m_create_row ? m_create_row("LoadingRow", *m_rows) : nullptr;
		if (row == nullptr) {
			break;
		}
		if (auto *icon = row->find_by_id<UI::Core::Image>("icon"); icon != nullptr && m_icon_of) {
			icon->set_texture(m_icon_of(progress.key.path));
		}
		m_row_views.push_back({
			.key = progress.key,
			.name = row->find_by_id<UI::Core::Label>("name"),
			.percent = row->find_by_id<UI::Core::Label>("percent"),
			.counts = row->find_by_id<UI::Core::Label>("counts"),
			.current = row->find_by_id<UI::Core::Label>("current"),
			.bar = row->find_by_id<UI::Core::ProgressBar>("bar"),
		});
	}
}

void LoadingBox::fill(Row &row, const AssetProgress &progress) {
	show_text(row.name, file_name(progress.key.path));
	show_text(row.percent, percent_of(progress.fraction));
	show_text(row.counts, counts_of(progress));
	show_text(row.current, progress.current == file_name(progress.key.path) ? std::string() : progress.current);
	show_fraction(row.bar, progress.fraction);
}

void LoadingBox::fill_folder(const Option<FolderImportProgress> &folder) {
	if (m_folder != nullptr) {
		m_folder->set_class("hidden", !folder);
	}
	if (!folder) {
		return;
	}
	show_text(m_folder_name, std::format("Importing {}/", file_name(folder->directory)));
	show_text(m_folder_count, std::format("{} / {}", folder->done, folder->total));
	show_text(m_folder_current, folder->current);
	show_fraction(m_folder_bar,
				  folder->total > 0 ? static_cast<F32>(folder->done) / static_cast<F32>(folder->total) : 0.F);
}

}
