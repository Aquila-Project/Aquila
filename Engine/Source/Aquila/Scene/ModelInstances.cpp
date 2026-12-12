#include "Aquila/Scene/ModelInstances.h"

#include "Aquila/Foundation/Text/StringUtils.h"
#include "Aquila/Assets/AssetLibrary.h"
#include "Aquila/Graphics/Assets/GraphicsAssets.h"
#include "Aquila/Graphics/Resources/MeshImporter.h"
#include "Aquila/Platform/Filesystem/VirtualFileSystem.h"
#include "Aquila/Scene/Components/MaterialComponent.h"
#include "Aquila/Scene/Components/MeshComponent.h"
#include "Aquila/Scene/Components/ModelComponent.h"
#include "Aquila/Scene/Components/TransformComponent.h"
#include "Aquila/Scene/Components/UnpackedModelComponent.h"
#include "Aquila/Scene/EntityManager.h"
#include "Aquila/Scene/Scene.h"

namespace Aquila::SceneManagement {

namespace {

using Assets::AssetLibrary;
using Graphics::Resources::Mesh;
using Graphics::Resources::MeshSource;
using Graphics::Resources::Model;
using Graphics::Resources::ModelPart;

std::string part_name(const Model &model, const ModelPart &part) {
	if (part.material && *part.material < model.materials.size() && !model.materials[*part.material].name.empty()) {
		return model.materials[*part.material].name;
	}
	return part.name.empty() ? "Mesh" : part.name;
}

std::vector<std::string> extract_materials(const Model &model) {
	std::vector<std::string> assets(model.materials.size());
	if (model.materials.empty()) {
		return assets;
	}
	auto *vfs = Platform::Filesystem::VirtualFileSystem::get();
	const std::filesystem::path file(model.path);
	std::string stem = Foundation::to_file_name(file.stem().string());
	if (stem.empty()) {
		stem = "Model";
	}
	const std::string directory = file.parent_path().generic_string() + "/" + stem + "_Materials";
	if (!vfs->create_dir(directory) && !vfs->exists(directory)) {
		AQUILA_LOG_WARNING("Model: can't create '{}', every part of '{}' gets its own copy of its material", directory,
						   model.path);
		return assets;
	}

	std::unordered_set<std::string> taken;
	for (Usize i = 0; i < model.materials.size(); ++i) {
		std::string name = Foundation::to_file_name(model.materials[i].name);
		if (name.empty()) {
			name = "Material";
		}
		while (!taken.insert(name).second) {
			name += "_" + std::to_string(i);
		}
		const std::string path = directory + "/" + name + std::string(Graphics::MATERIAL_EXTENSION);
		if (vfs->exists(path) || Graphics::save_material_file(path, model.materials[i].data)) {
			assets[i] = path;
		}
	}
	return assets;
}

struct Placement {
	const Model &model;
	std::vector<std::string> material_assets;
};

void add_part(Entity entity, const Placement &placement, Uint32 index) {
	const Model &model = placement.model;
	entity.add_component<Components::MeshComponent>().set_mesh(
		AssetLibrary::get()->load<Mesh>(MeshSource::asset(model.path, index).to_key()));
	const ModelPart &part = model.parts[index];
	if (!part.material || *part.material >= model.materials.size()) {
		entity.add_component<Components::MaterialComponent>(Graphics::MaterialData{});
		return;
	}
	if (const std::string &asset = placement.material_assets[*part.material]; !asset.empty()) {
		entity.add_component<Components::MaterialComponent>().asset = asset;
		return;
	}
	entity.add_component<Components::MaterialComponent>(model.materials[*part.material].data);
}

Entity add_node(EntityManager &entities, const Placement &placement, Uint32 index, Entity parent,
				const std::string &name) {
	const Model &model = placement.model;
	const Graphics::Resources::ModelNode &node = model.nodes[index];
	Entity entity = entities.create_entity(name);
	auto &transform = entity.get_component<Components::TransformComponent>();
	transform.set_local_position(node.position);
	transform.set_local_rotation(node.rotation);
	transform.set_local_scale(node.scale);
	if (parent.is_valid()) {
		entities.add_child(parent, entity);
	}

	if (node.meshes.size() == 1) {
		add_part(entity, placement, node.meshes.front());
	} else {
		for (Uint32 part : node.meshes) {
			Entity child = entities.create_entity(part_name(model, model.parts[part]));
			entities.add_child(entity, child);
			add_part(child, placement, part);
		}
	}
	for (Uint32 child : node.children) {
		const std::string &child_name = model.nodes[child].name;
		add_node(entities, placement, child, entity, child_name.empty() ? "Node" : child_name);
	}
	return entity;
}

}

Entity instantiate_model(Scene &scene, const std::string &path, Entity parent) {
	const Ref<Model> model = AssetLibrary::get()->load_now<Model>(Graphics::model_key(path)).get();
	if (!model || model->nodes.empty()) {
		return {};
	}
	const Placement placement{ .model = *model, .material_assets = extract_materials(*model) };
	const std::string name = std::filesystem::path(path).stem().string();
	Entity root = add_node(*scene.get_entity_manager(), placement, 0, parent, name.empty() ? "Model" : name);
	root.add_component<Components::UnpackedModelComponent>(Components::UnpackedModelComponent{ .path = path });
	return root;
}

Entity place_model(Scene &scene, const std::string &path, Entity parent) {
	const std::string stem = std::filesystem::path(path).stem().string();
	EntityManager &entities = *scene.get_entity_manager();
	Entity entity = entities.create_entity(stem.empty() ? "Model" : stem);
	if (parent.is_valid()) {
		entities.add_child(parent, entity);
	}
	entity.add_component<Components::ModelComponent>().set_path(path);
	return entity;
}

}
