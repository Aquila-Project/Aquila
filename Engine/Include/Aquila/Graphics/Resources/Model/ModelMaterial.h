#ifndef AQUILA_GRAPHICS_RESOURCES_MODEL_MATERIAL_H
#define AQUILA_GRAPHICS_RESOURCES_MODEL_MATERIAL_H

#include "Aquila/Graphics/Material/MaterialData.h"

namespace Aquila::Graphics::Resources {

struct ModelMaterial {
	std::string name;
	/// For the standard Lit shader. Texture paths are VFS paths next to the model.
	MaterialData data;
};

}

#endif
