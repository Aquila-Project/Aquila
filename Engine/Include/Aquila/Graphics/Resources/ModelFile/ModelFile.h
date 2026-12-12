#ifndef AQUILA_GRAPHICS_RESOURCES_MODEL_FILE_H
#define AQUILA_GRAPHICS_RESOURCES_MODEL_FILE_H

#include "Aquila/Graphics/Resources/ModelFile/ModelFileMaterial.h"
#include "Aquila/Graphics/Resources/ModelFile/ModelFileMesh.h"
#include "Aquila/Graphics/Resources/ModelFile/ModelFileNode.h"

namespace Aquila::Graphics::Resources {

struct ModelFile {
	std::vector<ModelFileMesh> meshes;
	std::vector<ModelFileNode> nodes;
	std::vector<ModelFileMaterial> materials;
	std::vector<std::string> files_read;
	Usize embedded_textures = 0;
};

}

#endif
