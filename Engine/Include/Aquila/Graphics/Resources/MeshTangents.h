#ifndef AQUILA_GRAPHICS_RESOURCES_MESH_TANGENTS_H
#define AQUILA_GRAPHICS_RESOURCES_MESH_TANGENTS_H

#include "Aquila/Graphics/Resources/Mesh.h"

namespace Aquila::Graphics::Resources {

void generate_tangents(MeshData &data, Uint32 first_vertex, Uint32 first_index);

}

#endif
