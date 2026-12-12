#ifndef AQUILA_EDITOR_MODEL_CONTENT_H
#define AQUILA_EDITOR_MODEL_CONTENT_H

#include "Aquila/Foundation/Registration.h"
#include "Aquila/Scene/Entity.h"
#include "Aquila/UI/Widgets/Inspectable.h"

namespace Aquila::UI::Core {
class Label;
}

namespace Editor {

class EditorContext;

/// The Model section's Status row: how far the model and everything it needs have loaded, and an ErrorBox when the
/// file doesn't import. Checked on the idle poll, so it follows the load without asking for frames itself.
class ModelContent final : public Aquila::UI::Core::IInspectorContent {
  public:
	ModelContent(Aquila::SceneManagement::Entity entity, EditorContext &context);

	void build_below(Aquila::UI::Core::PropertyGrid &grid) override;
	void refresh() override;

  private:
	void show_status();

	Aquila::SceneManagement::Entity m_entity;
	Aquila::UI::Core::PropertyGrid *m_grid = nullptr;
	Aquila::UI::Core::Label *m_status = nullptr;
	bool m_failed = false;
	Uint64 m_revision = 0;
	Aquila::Foundation::Registration m_poll;
};

}

#endif
