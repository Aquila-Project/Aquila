#ifndef AQUILA_GRAPHICS_ASSIMP_MODEL_BUILDER_H
#define AQUILA_GRAPHICS_ASSIMP_MODEL_BUILDER_H

#include "Aquila/Graphics/Resources/MeshImporter.h"
#include "assimp/scene.h"

namespace Aquila::Graphics::Resources {

/// Turns a scene assimp read into a Model: the node tree in engine space, one part per mesh (and per mirrored use
/// of it), the materials for the standard Lit shader. One per import, build() once.
class ModelBuilder {
  public:
	/// `path` is the model's VFS path, texture paths are resolved next to it.
	ModelBuilder(const aiScene &scene, const std::string &path);

	[[nodiscard]] Model build();
	/// Textures packed inside the file (.glb, data URIs), counted by build(). They aren't read yet.
	[[nodiscard]] Usize get_embedded_texture_count() const { return m_embedded.size(); }

  private:
	Uint32 add_node(const aiNode &node, const aiMatrix4x4 &parent_world, bool parent_mirrored);
	Uint32 add_part(Uint32 mesh_index, bool mirrored);
	Option<std::string> texture_path(const aiMaterial &material, aiTextureType type, Uint32 index);
	MaterialData to_material(const aiMaterial &material);

	const aiScene &m_scene;
	std::string m_directory;
	bool m_uris_encoded = false;
	Model m_model;
	/// (assimp mesh index, mirrored) to index in m_model.parts.
	std::map<std::pair<Uint32, bool>, Uint32> m_parts;
	std::set<std::string> m_embedded;
};

}

#endif
