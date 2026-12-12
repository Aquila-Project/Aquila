#ifndef AQUILA_GRAPHICS_RESOURCES_MODEL_INSTANCE_H
#define AQUILA_GRAPHICS_RESOURCES_MODEL_INSTANCE_H

#include "Aquila/Foundation/Math/MathTypes.h"
#include "Aquila/Foundation/PrimitiveTypes.h"

namespace Aquila::Graphics::Resources {

/// One place a part is drawn: a part used by several nodes has one instance per node.
struct ModelInstance {
	/// Index into Model::parts.
	Uint32 part = 0;
	/// The node chain's matrix, model space.
	Mat4 transform = Mat4(1.F);
};

}

#endif
