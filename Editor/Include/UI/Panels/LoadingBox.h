#ifndef AQUILA_EDITOR_LOADING_BOX_H
#define AQUILA_EDITOR_LOADING_BOX_H

#include "Aquila/Assets/AssetProgress.h"
#include "Aquila/Foundation/Timer.h"

namespace Aquila::GFX {
class GfxTexture;
}

namespace Aquila::UI::Core {
class Label;
class ProgressBar;
class View;
}

namespace Editor {

/// What the asset library is loading, for the status bar and the loading box.
struct LoadingState {
	std::vector<Aquila::Assets::AssetProgress> roots;
	Option<Aquila::Assets::FolderImportProgress> folder;

	[[nodiscard]] bool is_empty() const { return roots.empty() && !folder; }
};

/// The box over a dimmed editor while assets load (`loading-modal` in editor.aqlayout): one LoadingRow per load, then
/// the background import of a folder. It only shows once loading has gone on for K_DELAY, so a quick texture reload
/// doesn't flash it. While it shows, the editor takes no input (EditorModule asks is_visible()).
class LoadingBox {
  public:
	static constexpr F64 K_DELAY = 0.3;

	using RowFactory = Delegate<Aquila::UI::Core::View *(std::string_view component, Aquila::UI::Core::View &parent)>;
	using IconLookup = Delegate<Aquila::GFX::GfxTexture *(const std::string &path)>;

	/// Finds the box's parts under `layout_root`.
	void build(Aquila::UI::Core::View &layout_root, RowFactory create_row, IconLookup icon_of);
	/// Every frame. Rows are rebuilt only when the set of loads changes, otherwise only what differs is touched, so an
	/// unchanged state redraws nothing. Asks for one frame at the end of the delay instead of spinning.
	void update(const LoadingState &state);

	[[nodiscard]] bool is_visible() const { return m_visible; }

  private:
	struct Row {
		Aquila::Assets::AssetKey key;
		Aquila::UI::Core::Label *name = nullptr;
		Aquila::UI::Core::Label *percent = nullptr;
		Aquila::UI::Core::Label *counts = nullptr;
		Aquila::UI::Core::Label *current = nullptr;
		Aquila::UI::Core::ProgressBar *bar = nullptr;
	};

	void set_visible(bool visible);
	void fill_rows(const LoadingState &state);
	void rebuild(const std::vector<Aquila::Assets::AssetProgress> &roots);
	void fill(Row &row, const Aquila::Assets::AssetProgress &progress);
	void fill_folder(const Option<Aquila::Assets::FolderImportProgress> &folder);

	Aquila::UI::Core::View *m_modal = nullptr;
	Aquila::UI::Core::Label *m_title = nullptr;
	Aquila::UI::Core::View *m_rows = nullptr;
	Aquila::UI::Core::Label *m_more = nullptr;
	Aquila::UI::Core::View *m_folder = nullptr;
	Aquila::UI::Core::Label *m_folder_name = nullptr;
	Aquila::UI::Core::Label *m_folder_count = nullptr;
	Aquila::UI::Core::Label *m_folder_current = nullptr;
	Aquila::UI::Core::ProgressBar *m_folder_bar = nullptr;
	RowFactory m_create_row;
	IconLookup m_icon_of;
	std::vector<Row> m_row_views;
	Option<Aquila::Foundation::TimePoint> m_loading_since;
	bool m_wake_requested = false;
	bool m_visible = false;
};

/// "Loading", "Importing" or "Reading" for where `progress` stands.
[[nodiscard]] std::string_view loading_verb(const Aquila::Assets::AssetProgress &progress);
/// Sets the label's text and hides it when the text is empty. Null-safe.
void show_text(Aquila::UI::Core::Label *label, std::string text);
/// Moves the bar only when the value changed by at least half a percent. Null-safe.
void show_fraction(Aquila::UI::Core::ProgressBar *bar, F32 fraction);

}

#endif
