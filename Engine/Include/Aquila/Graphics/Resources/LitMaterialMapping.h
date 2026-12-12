#ifndef AQUILA_GRAPHICS_RESOURCES_LIT_MATERIAL_MAPPING_H
#define AQUILA_GRAPHICS_RESOURCES_LIT_MATERIAL_MAPPING_H

#include "Aquila/Graphics/Material/MaterialData.h"
#include "Aquila/Graphics/Resources/ModelFile/ModelFileMaterial.h"

namespace Aquila::Graphics::Resources {

[[nodiscard]] MaterialData to_lit_material(const ModelFileMaterial &material);

}

#endif
