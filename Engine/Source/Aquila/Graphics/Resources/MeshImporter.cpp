#include "Aquila/Graphics/Resources/MeshImporter.h"

#include "Aquila/Foundation/Macros.h"
#include "Aquila/Graphics/Resources/FlattenModel.h"
#include "Aquila/Graphics/Resources/ModelConverter.h"
#include "Aquila/Graphics/Resources/ModelFile/DefaultModelReader.h"

namespace Aquila::Graphics::Resources {

namespace {

Option<ModelFile> read_file(const std::string &path, std::vector<std::string> *files_read) {
	Option<ModelFile> file = default_model_reader().read(path);
	if (file && files_read != nullptr) {
		*files_read = file->files_read;
	}
	return file;
}
}

Option<MeshData> import_mesh(const std::string &path, std::vector<std::string> *files_read) {
	const Option<ModelFile> file = read_file(path, files_read);
	if (!file) {
		return std::nullopt;
	}

	MeshData data = flatten_model(ModelConverter(*file, path).convert());
	if (data.vertices.empty()) {
		AQUILA_LOG_ERROR("MeshImporter: {} has no geometry", path);
		return std::nullopt;
	}

	AQUILA_LOG_INFO("MeshImporter: {} - {} vertices, {} indices, {} primitives", path, data.vertices.size(),
					data.indices.size(), data.primitives.size());
	return data;
}

Option<Model> import_model(const std::string &path, std::vector<std::string> *files_read) {
	const Option<ModelFile> file = read_file(path, files_read);
	if (!file) {
		return std::nullopt;
	}

	Model model = ModelConverter(*file, path).convert();
	if (model.parts.empty()) {
		AQUILA_LOG_ERROR("MeshImporter: {} has no geometry", path);
		return std::nullopt;
	}
	if (file->embedded_textures > 0) {
		AQUILA_LOG_WARNING("MeshImporter: {} keeps {} textures inside the file, they aren't loaded yet", path,
						   file->embedded_textures);
	}

	AQUILA_LOG_INFO("MeshImporter: {} - {} parts, {} nodes, {} materials", path, model.parts.size(), model.nodes.size(),
					model.materials.size());
	return model;
}

}
