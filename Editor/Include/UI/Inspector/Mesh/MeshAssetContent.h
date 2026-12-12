#pragma once

#include "Aquila/Foundation/Registration.h"
#include "Aquila/UI/Widgets/Inspectable.h"

namespace Aquila::UI::Core {
class Label;
}

namespace Editor {

class EditorContext;

/// A model file's counts, read from the summary its import left in the Imported folder: the model is never loaded or
/// imported here, so clicking a big file is instant. Until the import is there (the background import is still on
/// it) the rows show "-" and fill in by themselves. Read only.
class MeshAssetContent final : public Aquila::UI::Core::IInspectorContent {
  public:
	explicit MeshAssetContent(std::string path);
	~MeshAssetContent() override;

	void build_below(Aquila::UI::Core::PropertyGrid &grid) override;

  private:
	/// False while there's no summary yet.
	bool show_summary();

	std::string m_path;
	Aquila::UI::Core::Label *m_parts = nullptr;
	Aquila::UI::Core::Label *m_materials = nullptr;
	Aquila::UI::Core::Label *m_textures = nullptr;
	Aquila::UI::Core::Label *m_vertices = nullptr;
	Aquila::UI::Core::Label *m_triangles = nullptr;
	Aquila::Foundation::Registration m_poll;
};

[[nodiscard]] Option<Aquila::UI::Core::Inspectable> inspect_mesh_asset(const std::string &path, EditorContext &context);

}
