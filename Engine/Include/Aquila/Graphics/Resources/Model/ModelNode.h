#ifndef AQUILA_GRAPHICS_RESOURCES_MODEL_NODE_H
#define AQUILA_GRAPHICS_RESOURCES_MODEL_NODE_H

#include "Aquila/Foundation/Math/MathTypes.h"
#include "Aquila/Foundation/PrimitiveTypes.h"

namespace Aquila::Graphics::Resources {

/// One node of a model file. The transform is local to its parent, in engine space, and never mirrored: a mirror
/// in the file goes into the meshes below it instead (see Model), so the scale is always positive.
struct ModelNode {
	std::string name;
	Vec3 position = Vec3(0.F);
	Quaternion rotation = Quaternion(1.F, 0.F, 0.F, 0.F);
	Vec3 scale = Vec3(1.F);
	/// Indices into Model::parts.
	std::vector<Uint32> meshes;
	/// Indices into Model::nodes, always after this node's own.
	std::vector<Uint32> children;
};

}

#endif
