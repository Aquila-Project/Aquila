#ifndef AQUILA_GRAPHICS_RESOURCES_FLATTEN_MODEL_H
#define AQUILA_GRAPHICS_RESOURCES_FLATTEN_MODEL_H

#include "Aquila/Graphics/Resources/Mesh.h"
#include "Aquila/Graphics/Resources/Model/Model.h"

namespace Aquila::Graphics::Resources {

[[nodiscard]] MeshData flatten_model(const Model &model);

}

#endif
