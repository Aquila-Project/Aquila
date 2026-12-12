#pragma once

#include "Aquila/Scene/SceneStatistics.h"
#include "UI/Panels/LoadingBox.h"

namespace Aquila::UI::Core {
class Label;
class ProgressBar;
class View;
} // namespace Aquila::UI::Core

namespace Editor {

class StatusBar {
  public:
	void build(Aquila::UI::Core::View *layout_root);
	void update(const Aquila::SceneManagement::SceneStatistics &statistics, const std::string &selected_name);
	/// Every frame, also while the bar is hidden: "Loading <file>" with a bar while anything loads. Only what changed
	/// is touched, so an idle editor still draws nothing.
	void update_loading(const LoadingState &loading);

	void set_visible(bool visible);
	[[nodiscard]] bool is_visible() const { return m_visible; }

  private:
	struct Field {
		Aquila::UI::Core::Label *label = nullptr;
		std::string text;
	};

	void show(Field &field, std::string text);

	Aquila::UI::Core::View *m_root = nullptr;
	Field m_selection;
	Aquila::UI::Core::View *m_loading = nullptr;
	Aquila::UI::Core::Label *m_loading_text = nullptr;
	Aquila::UI::Core::Label *m_loading_more = nullptr;
	Aquila::UI::Core::ProgressBar *m_loading_bar = nullptr;
	Field m_objects;
	Field m_lights;
	Field m_vertices;
	Field m_triangles;
	bool m_visible = true;
};

} // namespace Editor
