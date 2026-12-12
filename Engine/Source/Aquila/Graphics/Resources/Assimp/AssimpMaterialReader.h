#ifndef AQUILA_GRAPHICS_ASSIMP_MATERIAL_READER_H
#define AQUILA_GRAPHICS_ASSIMP_MATERIAL_READER_H

#include "Aquila/Graphics/Resources/ModelFile/ModelFileMaterial.h"
#include "assimp/scene.h"

namespace Aquila::Graphics::Resources {

class AssimpMaterialReader {
  public:
	AssimpMaterialReader(const aiScene &scene, const std::string &path);

	[[nodiscard]] ModelFileMaterial read(const aiMaterial &material);
	[[nodiscard]] Usize get_embedded_texture_count() const { return m_embedded.size(); }

  private:
	Option<std::string> texture_path(const aiMaterial &material, aiTextureType type, Uint32 index);

	const aiScene &m_scene;
	std::string m_directory;
	bool m_uris_encoded = false;
	std::set<std::string> m_embedded;
};

}

#endif
