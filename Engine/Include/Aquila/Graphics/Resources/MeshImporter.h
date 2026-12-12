#ifndef AQUILA_GRAPHICS_RESOURCES_MESH_IMPORTER_H
#define AQUILA_GRAPHICS_RESOURCES_MESH_IMPORTER_H

#include "Aquila/Graphics/Material/MaterialData.h"
#include "Aquila/Graphics/Resources/Mesh.h"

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

/// The triangles of one material. The mesh is in its node's space, not moved by any node, and its source is
/// MeshSource::asset(model path, index of this part).
struct ModelPart {
	std::string name;
	/// Index into Model::materials, nullopt when the file gives none.
	Option<Uint32> material;
	Unique<Mesh> mesh;
};

struct ModelMaterial {
	std::string name;
	/// For the standard Lit shader. Texture paths are VFS paths next to the model.
	MaterialData data;
};

/// One place a part is drawn: a part used by several nodes has one instance per node.
struct ModelInstance {
	/// Index into Model::parts.
	Uint32 part = 0;
	/// The node chain's matrix, model space.
	Mat4 transform = Mat4(1.F);
};

/// A model file split into its parts. `nodes[0]` is the root. Nodes with no part anywhere below them are left out,
/// the root is always there.
///
/// A mesh used by several nodes is one part, unless some of those nodes are mirrored (negative determinant): the
/// mirrored ones share a second, mirrored copy, so the nodes themselves keep a positive scale and nothing renders
/// inside out.
struct Model {
	/// VFS path of the file.
	std::string path;
	std::vector<ModelNode> nodes;
	std::vector<ModelPart> parts;
	std::vector<ModelMaterial> materials;
	/// Every part as the file places it, from compute_model_instances(). Filled when the model is read from the
	/// Imported folder, empty straight out of import_model().
	std::vector<ModelInstance> instances;
};

/// Reads a model file through the VFS with assimp. Every mesh in the file becomes one primitive and the whole
/// thing is centred on the origin. Blocks while it reads and parses. Any thread.
/// @param files_read when set, gets every other file the import opened (a glTF's .bin), for caches
/// @return nullopt when the file can't be read or parsed, the reason is logged
[[nodiscard]] Option<MeshData> import_mesh(const std::string &path, std::vector<std::string> *files_read = nullptr);

/// Same file, split: one part per mesh and material, the node tree and the materials. Nothing is centred. Textures
/// packed inside the file (.glb, data URIs) aren't read yet, a warning says so.
/// @param files_read when set, gets every other file the import opened
/// @return nullopt when the file can't be read or parsed, the reason is logged
[[nodiscard]] Option<Model> import_model(const std::string &path, std::vector<std::string> *files_read = nullptr);

/// Walks the node tree once: one instance per node and part, with the node's matrix composed from the root.
[[nodiscard]] std::vector<ModelInstance> compute_model_instances(const Model &model);
}

#endif
