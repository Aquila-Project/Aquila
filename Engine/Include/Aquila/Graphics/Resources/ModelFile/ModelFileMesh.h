#ifndef AQUILA_GRAPHICS_RESOURCES_MODEL_FILE_MESH_H
#define AQUILA_GRAPHICS_RESOURCES_MODEL_FILE_MESH_H

#include "Aquila/Foundation/Math/MathTypes.h"
#include "Aquila/Foundation/PrimitiveTypes.h"

namespace Aquila::Graphics::Resources {

struct ModelFileMesh {
	std::string name;
	std::vector<Vec3> positions;
	std::vector<Vec3> normals;
	std::vector<Vec2> uvs;
	std::vector<Vec4> tangents;
	std::vector<Uint32> indices;
	Option<Uint32> material;
};

}

#endif
