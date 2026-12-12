#ifndef AQUILA_SCENE_MODEL_COMPONENT_H
#define AQUILA_SCENE_MODEL_COMPONENT_H

#include "Aquila/Assets/AssetLibrary.h"
#include "Aquila/Graphics/Assets/GraphicsAssets.h"
#include "Aquila/Graphics/Resources/MeshImporter.h"

namespace Aquila::SceneManagement::Components {

/// Draws a whole model file from one entity: every part where the file puts it, moved by the entity's transform,
/// with the model's own materials. Nothing is drawn until the model, its materials and their textures are all loaded
/// (AssetLibrary::is_complete), so it never shows half done.
struct ModelComponent {
	/// Loading or loaded. Its key is what scenes save, so a model still loading is saved too.
	Assets::AssetRef<Graphics::Resources::Model> model;
	bool cast_shadows = true;
	bool receive_shadows = true;

	/// VFS path of the model file, empty when there's none.
	[[nodiscard]] const std::string &get_path() const { return model.get_key().path; }
	/// Starts loading it, never blocks. Main thread.
	void set_path(const std::string &path) {
		model = path.empty() ? Assets::AssetRef<Graphics::Resources::Model>()
							 : Assets::AssetLibrary::get()->load<Graphics::Resources::Model>(Graphics::model_key(path));
	}
};

}

#endif
