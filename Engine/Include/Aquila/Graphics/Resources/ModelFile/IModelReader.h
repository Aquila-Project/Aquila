#ifndef AQUILA_GRAPHICS_RESOURCES_I_MODEL_READER_H
#define AQUILA_GRAPHICS_RESOURCES_I_MODEL_READER_H

#include "Aquila/Graphics/Resources/ModelFile/ModelFile.h"

namespace Aquila::Graphics::Resources {

class IModelReader {
  public:
	virtual ~IModelReader() = default;

	[[nodiscard]] virtual std::vector<std::string> get_extensions() const = 0;
	[[nodiscard]] virtual Option<ModelFile> read(const std::string &path) const = 0;
};

}

#endif
