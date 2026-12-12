#ifndef AQUILA_GRAPHICS_ASSIMP_MESH_CONVERSION_H
#define AQUILA_GRAPHICS_ASSIMP_MESH_CONVERSION_H

#include "Aquila/Graphics/Resources/Mesh.h"
#include "assimp/scene.h"

namespace Aquila::Graphics::Resources {

/// A node's world matrix, ready to move positions, directions (tangents) and normals (inverse transpose).
struct NodeTransform {
	aiMatrix4x4 point;
	aiMatrix3x3 direction;
	aiMatrix3x3 normal;
	/// Negative determinant: the node mirrors what's under it.
	bool mirrored = false;
};

[[nodiscard]] NodeTransform make_node_transform(const aiMatrix4x4 &world);

/// Scale by -1 on X, what turns assimp's right-handed space into the engine's left-handed one.
[[nodiscard]] aiMatrix4x4 x_mirror();

/// Appends `mesh`, moved by `transform`, to `data` as one more primitive, in engine space (X flipped, v flipped,
/// front faces clockwise). Tangents the file doesn't have are generated.
void append_mesh(const aiMesh &mesh, const NodeTransform &transform, MeshData &data);

}

#endif
