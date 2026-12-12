#include "Assets/AssetTypes.h"

#include "Aquila/Assets/AssetLibrary.h"
#include "Aquila/Foundation/Macros.h"
#include "Aquila/Foundation/Serialization/BinaryReader.h"
#include "Aquila/Foundation/Serialization/BinaryWriter.h"
#include "Aquila/Graphics/Assets/GraphicsAssets.h"
#include "Aquila/Graphics/Resources/MeshImporter.h"
#include "Aquila/Graphics/Resources/ModelFile/DefaultModelReader.h"
#include "Aquila/Graphics/Resources/ProceduralMeshes.h"

namespace Aquila::Graphics {

namespace {

using Foundation::BinaryReader;
using Foundation::BinaryWriter;
using Resources::Mesh;
using Resources::MeshData;
using Resources::MeshSource;
using Resources::Model;
using Resources::ModelNode;
using Resources::ModelPart;

void write_mesh(BinaryWriter &writer, const Mesh &mesh) {
	writer.array(std::span<const RHI::Vertex>(mesh.get_vertices()));
	writer.array(std::span<const Uint32>(mesh.get_indices()));
	writer.array(std::span<const RHI::GPUMeshPrimitive>(mesh.get_primitives()));
	writer.value(mesh.get_surface());
}

Unique<Mesh> read_mesh(BinaryReader &reader, MeshSource source) {
	MeshData data;
	Resources::MeshSurface surface;
	if (!reader.array(data.vertices) || !reader.array(data.indices) || !reader.array(data.primitives) ||
		!reader.value(surface)) {
		return nullptr;
	}
	auto mesh = std::make_unique<Mesh>(source.describe());
	mesh->set_data(std::move(data), std::move(source), surface);
	return mesh;
}

Ref<Mesh> make_mesh(MeshData data, MeshSource source) {
	auto mesh = std::make_shared<Mesh>(source.describe());
	mesh->set_data(std::move(data), std::move(source));
	return mesh;
}

std::vector<Uint8> write_model(const Model &model) {
	BinaryWriter writer;
	writer.u32(static_cast<Uint32>(model.nodes.size()));
	for (const ModelNode &node : model.nodes) {
		writer.string(node.name);
		writer.value(node.position);
		writer.value(node.rotation);
		writer.value(node.scale);
		writer.array(std::span<const Uint32>(node.meshes));
		writer.array(std::span<const Uint32>(node.children));
	}
	writer.u32(static_cast<Uint32>(model.parts.size()));
	for (const ModelPart &part : model.parts) {
		writer.string(part.name);
		writer.u8(part.material ? 1 : 0);
		writer.u32(part.material.value_or(0));
		write_mesh(writer, *part.mesh);
	}
	writer.u32(static_cast<Uint32>(model.materials.size()));
	for (const Resources::ModelMaterial &material : model.materials) {
		writer.string(material.name);
		writer.string(material_to_json(material.data).dump());
	}
	return writer.take();
}

Ref<Model> read_model(const std::string &path, std::span<const Uint8> bytes) {
	BinaryReader reader(bytes);
	auto model = std::make_shared<Model>();
	model->path = path;

	Uint32 count = 0;
	if (!reader.u32(count)) {
		return nullptr;
	}
	model->nodes.resize(count);
	for (ModelNode &node : model->nodes) {
		if (!reader.string(node.name) || !reader.value(node.position) || !reader.value(node.rotation) ||
			!reader.value(node.scale) || !reader.array(node.meshes) || !reader.array(node.children)) {
			return nullptr;
		}
	}

	if (!reader.u32(count)) {
		return nullptr;
	}
	for (Uint32 i = 0; i < count; ++i) {
		ModelPart &part = model->parts.emplace_back();
		Uint8 has_material = 0;
		Uint32 material = 0;
		if (!reader.string(part.name) || !reader.u8(has_material) || !reader.u32(material)) {
			return nullptr;
		}
		part.material = has_material != 0 ? Option<Uint32>(material) : std::nullopt;
		part.mesh = read_mesh(reader, MeshSource::asset(path, i));
		if (!part.mesh) {
			return nullptr;
		}
	}

	if (!reader.u32(count)) {
		return nullptr;
	}
	model->materials.resize(count);
	for (Resources::ModelMaterial &material : model->materials) {
		std::string json;
		if (!reader.string(material.name) || !reader.string(json)) {
			return nullptr;
		}
		material.data = parse_material_file(json).value_or(MaterialData{});
	}
	model->instances = Resources::compute_model_instances(*model);
	return model;
}

nlohmann::ordered_json summarize_model(const Assets::AssetKey &, const Ref<void> &value) {
	const Model &model = *std::static_pointer_cast<Model>(value);
	Uint64 vertices = 0;
	Uint64 triangles = 0;
	for (const Resources::ModelInstance &instance : model.instances) {
		const Mesh &mesh = *model.parts[instance.part].mesh;
		vertices += mesh.get_surface().positions;
		triangles += (mesh.has_index_buffer() ? mesh.get_index_count() : mesh.get_vertex_count()) / 3;
	}
	std::set<std::string> textures;
	for (const Resources::ModelMaterial &material : model.materials) {
		for (const Assets::AssetKey &texture : texture_keys_of(material.data)) {
			textures.insert(texture.path);
		}
	}
	return {
		{ "nodes", model.nodes.size() },
		{ "parts", model.instances.size() },
		{ "materials", model.materials.size() },
		{ "textures", textures.size() },
		{ "vertices", vertices },
		{ "triangles", triangles },
	};
}

std::vector<Assets::AssetKey> needs_of_model(const Assets::AssetKey &key, const Ref<void> &value) {
	const Model &model = *std::static_pointer_cast<Model>(value);
	std::vector<Assets::AssetKey> needs;
	std::set<Option<Uint32>> materials;
	for (Uint32 i = 0; i < model.parts.size(); ++i) {
		needs.push_back(MeshSource::asset(key.path, i).to_key());
		materials.insert(model.parts[i].material);
	}
	if (Assets::AssetLibrary::get()->find_type(MODEL_MATERIAL_ASSET) == nullptr) {
		return needs;
	}
	for (const Option<Uint32> &material : materials) {
		needs.push_back(model_material_key(key.path, material));
	}
	return needs;
}

Option<Uint32> part_index(const Assets::AssetKey &key) {
	Uint32 index = 0;
	const char *end = key.variant.data() + key.variant.size();
	if (std::from_chars(key.variant.data(), end, index).ptr != end || key.variant.empty()) {
		return std::nullopt;
	}
	return index;
}

}

Assets::AssetType model_asset_type() {
	return {
		.id = std::string(MODEL_ASSET),
		.version = 5,
		.extensions = Resources::default_model_reader().get_extensions(),
		.default_variant = {},
		.label = "Models",
		.import = [](const Assets::AssetKey &key,
					 std::vector<std::string> &dependencies) -> Option<std::vector<Uint8>> {
			const Option<Model> model = Resources::import_model(key.path, &dependencies);
			return model ? Option<std::vector<Uint8>>(write_model(*model)) : std::nullopt;
		},
		.read = [](const Assets::AssetKey &key, std::span<const Uint8> bytes) -> Ref<void> {
			return read_model(key.path, bytes);
		},
		.finish = {},
		.summarize = summarize_model,
		.generated = false,
		.parent = {},
		.extract = {},
		.needs = needs_of_model,
	};
}

Assets::AssetType model_part_asset_type() {
	return {
		.id = std::string(MODEL_PART_ASSET),
		.version = 1,
		.extensions = {},
		.default_variant = {},
		.label = "Meshes",
		.import = {},
		.read = {},
		.finish = {},
		.summarize = {},
		.generated = false,
		.parent = std::string(MODEL_ASSET),
		.extract = [](const Assets::AssetKey &key, const Ref<void> &parent) -> Ref<void> {
			const Ref<Model> model = std::static_pointer_cast<Model>(parent);
			const Option<Uint32> index = part_index(key);
			if (!index || *index >= model->parts.size()) {
				AQUILA_LOG_ERROR("Model: {} has no part {}", key.path, key.variant);
				return nullptr;
			}
			return Ref<Mesh>(model, model->parts[*index].mesh.get());
		},
		.needs = {},
	};
}

Assets::AssetType mesh_asset_type() {
	return {
		.id = std::string(MESH_ASSET),
		.version = 4,
		.extensions = {},
		.default_variant = {},
		.label = {},
		.import = [](const Assets::AssetKey &key,
					 std::vector<std::string> &dependencies) -> Option<std::vector<Uint8>> {
			Option<MeshData> data = Resources::import_mesh(key.path, &dependencies);
			if (!data) {
				return std::nullopt;
			}
			BinaryWriter writer;
			write_mesh(writer, *make_mesh(std::move(*data), MeshSource::asset(key.path)));
			return writer.take();
		},
		.read = [](const Assets::AssetKey &key, std::span<const Uint8> bytes) -> Ref<void> {
			BinaryReader reader(bytes);
			return Ref<Mesh>(read_mesh(reader, MeshSource::asset(key.path)));
		},
		.finish = {},
		.summarize = {},
		.generated = false,
		.parent = {},
		.extract = {},
		.needs = {},
	};
}

Assets::AssetType procedural_mesh_asset_type() {
	return {
		.id = std::string(PROCEDURAL_MESH_ASSET),
		.version = 1,
		.extensions = {},
		.default_variant = {},
		.label = {},
		.import = {},
		.read = [](const Assets::AssetKey &key, std::span<const Uint8>) -> Ref<void> {
			Option<MeshSource> source = MeshSource::from_key(key);
			return source ? std::make_shared<MeshSource>(std::move(*source)) : nullptr;
		},
		.finish = [](const Assets::AssetKey &, const Ref<void> &value) -> Ref<void> {
			const MeshSource &source = *std::static_pointer_cast<MeshSource>(value);
			Option<MeshData> data = Resources::MeshGenerators::instance().generate(source);
			if (!data) {
				AQUILA_LOG_ERROR("Mesh: no procedural mesh '{}'", source.generator);
				return nullptr;
			}
			return make_mesh(std::move(*data), source);
		},
		.summarize = {},
		.generated = true,
		.parent = {},
		.extract = {},
		.needs = {},
	};
}

}
