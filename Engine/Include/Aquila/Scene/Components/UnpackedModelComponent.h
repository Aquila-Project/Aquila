#ifndef AQUILA_SCENE_UNPACKED_MODEL_COMPONENT_H
#define AQUILA_SCENE_UNPACKED_MODEL_COMPONENT_H

#include "Aquila/Foundation/PrimitiveTypes.h"

namespace Aquila::SceneManagement::Components {

/// Marks the root of a model placed as entities with instantiate_model() and remembers its file. The nodes and parts
/// below it are ordinary entities, editing them doesn't touch the file. Draws nothing itself. Scenes saved before
/// ModelComponent drew models have this, saved as "model_component".
struct UnpackedModelComponent {
	/// VFS path of the model file.
	std::string path;
};

}

#endif
