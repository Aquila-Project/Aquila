#include "Aquila/Graphics/Resources/ModelFile/DefaultModelReader.h"

#include "Resources/Assimp/AssimpModelReader.h"

namespace Aquila::Graphics::Resources {

const IModelReader &default_model_reader() {
	static const AssimpModelReader reader;
	return reader;
}

}
