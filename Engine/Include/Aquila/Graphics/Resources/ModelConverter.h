#ifndef AQUILA_GRAPHICS_RESOURCES_MODEL_CONVERTER_H
#define AQUILA_GRAPHICS_RESOURCES_MODEL_CONVERTER_H

#include "Aquila/Graphics/Resources/Model/Model.h"
#include "Aquila/Graphics/Resources/ModelFile/ModelFile.h"

namespace Aquila::Graphics::Resources {

class ModelConverter {
  public:
	ModelConverter(const ModelFile &file, std::string path);

	[[nodiscard]] Model convert();

  private:
	Uint32 add_node(Uint32 index, const Mat4 &parent_world, bool parent_mirrored, Usize depth);
	Uint32 add_part(Uint32 index, bool mirrored);
	[[nodiscard]] bool has_meshes(Uint32 index, Usize depth) const;
	[[nodiscard]] bool is_drawable(Uint32 mesh) const;

	const ModelFile &m_file;
	Model m_model;
	std::map<std::pair<Uint32, bool>, Uint32> m_parts;
};

}

#endif
