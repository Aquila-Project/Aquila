#ifndef AQUILA_GRAPHICS_RESOURCES_MODEL_FILE_NODE_H
#define AQUILA_GRAPHICS_RESOURCES_MODEL_FILE_NODE_H

#include "Aquila/Foundation/Math/MathTypes.h"
#include "Aquila/Foundation/PrimitiveTypes.h"

namespace Aquila::Graphics::Resources {

struct ModelFileNode {
	std::string name;
	Mat4 transform = Mat4(1.F);
	std::vector<Uint32> meshes;
	std::vector<Uint32> children;
};

}

#endif
