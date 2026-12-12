#ifndef AQUILA_GRAPHICS_RESOURCES_MODEL_PART_H
#define AQUILA_GRAPHICS_RESOURCES_MODEL_PART_H

#include "Aquila/Graphics/Resources/Mesh.h"

namespace Aquila::Graphics::Resources {

/// The triangles of one material. The mesh is in its node's space, not moved by any node, and its source is
/// MeshSource::asset(model path, index of this part).
struct ModelPart {
	std::string name;
	/// Index into Model::materials, nullopt when the file gives none.
	Option<Uint32> material;
	Unique<Mesh> mesh;
};

}

#endif
