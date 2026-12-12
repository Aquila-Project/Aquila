#ifndef AQUILA_GRAPHICS_ASSIMP_MODEL_READER_H
#define AQUILA_GRAPHICS_ASSIMP_MODEL_READER_H

#include "Aquila/Graphics/Resources/ModelFile/IModelReader.h"

namespace Aquila::Graphics::Resources {

class AssimpModelReader final : public IModelReader {
  public:
	[[nodiscard]] std::vector<std::string> get_extensions() const override;
	[[nodiscard]] Option<ModelFile> read(const std::string &path) const override;
};

}

#endif
