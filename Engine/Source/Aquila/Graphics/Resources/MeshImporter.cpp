#include "Aquila/Graphics/Resources/MeshImporter.h"

#include "Aquila/Foundation/Macros.h"
#include "Aquila/Foundation/Math/Math.h"
#include "Aquila/Platform/Filesystem/VirtualFileSystem.h"
#include "Resources/Assimp/MeshConversion.h"
#include "Resources/Assimp/ModelBuilder.h"
#include "Resources/Assimp/VfsIOSystem.h"
#include "assimp/Importer.hpp"
#include "assimp/postprocess.h"

namespace Aquila::Graphics::Resources {

namespace {

using Platform::Filesystem::VirtualFileSystem;

constexpr Int64 K_FULL_PROCESSING_LIMIT = Int64{ 5 } * 1024 * 1024;

const aiScene *read_scene(Assimp::Importer &importer, const std::string &path, std::vector<std::string> *files_read) {
	const Int64 file_size = VirtualFileSystem::get()->get_file_size(path);
	if (file_size < 0) {
		AQUILA_LOG_ERROR("MeshImporter: can't open {}", path);
		return nullptr;
	}
	if (file_size == 0) {
		AQUILA_LOG_ERROR("MeshImporter: {} is empty", path);
		return nullptr;
	}

	Uint32 flags = aiProcess_Triangulate | aiProcess_JoinIdenticalVertices | aiProcess_ImproveCacheLocality;
	if (file_size < K_FULL_PROCESSING_LIMIT) {
		flags |= aiProcess_GenSmoothNormals | aiProcess_GenUVCoords;
	}

	std::vector<std::string> opened;
	importer.SetIOHandler(new VfsIOSystem(&opened));
	const aiScene *scene = importer.ReadFile(path, flags);
	if (files_read != nullptr) {
		std::erase(opened, path);
		*files_read = std::move(opened);
	}
	if (scene == nullptr || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) != 0U || scene->mRootNode == nullptr) {
		AQUILA_LOG_ERROR("MeshImporter: assimp can't read {}: {}", path, importer.GetErrorString());
		return nullptr;
	}
	return scene;
}

void append_node(const aiScene &scene, const aiNode &node, const aiMatrix4x4 &parent, MeshData &data) {
	const aiMatrix4x4 world = parent * node.mTransformation;
	const NodeTransform transform = make_node_transform(world);
	for (Uint32 i = 0; i < node.mNumMeshes; i++) {
		append_mesh(*scene.mMeshes[node.mMeshes[i]], transform, data);
	}
	for (Uint32 i = 0; i < node.mNumChildren; i++) {
		append_node(scene, *node.mChildren[i], world, data);
	}
}

void center_at_origin(std::vector<RHI::Vertex> &vertices) {
	if (vertices.empty()) {
		return;
	}
	Vec3 min_b = vertices.front().pos;
	Vec3 max_b = vertices.front().pos;
	for (const auto &v : vertices) {
		min_b = Math::min(min_b, v.pos);
		max_b = Math::max(max_b, v.pos);
	}
	const Vec3 center = (min_b + max_b) * 0.5F;
	for (auto &v : vertices) {
		v.pos -= center;
	}
}
}

Option<MeshData> import_mesh(const std::string &path, std::vector<std::string> *files_read) {
	Assimp::Importer importer;
	const aiScene *scene = read_scene(importer, path, files_read);
	if (scene == nullptr) {
		return std::nullopt;
	}

	MeshData data;
	append_node(*scene, *scene->mRootNode, aiMatrix4x4(), data);
	if (data.vertices.empty()) {
		AQUILA_LOG_ERROR("MeshImporter: {} has no geometry", path);
		return std::nullopt;
	}
	center_at_origin(data.vertices);

	AQUILA_LOG_INFO("MeshImporter: {} - {} vertices, {} indices, {} primitives", path, data.vertices.size(),
					data.indices.size(), data.primitives.size());
	return data;
}

Option<Model> import_model(const std::string &path, std::vector<std::string> *files_read) {
	Assimp::Importer importer;
	const aiScene *scene = read_scene(importer, path, files_read);
	if (scene == nullptr) {
		return std::nullopt;
	}

	ModelBuilder builder(*scene, path);
	Model model = builder.build();
	if (model.parts.empty()) {
		AQUILA_LOG_ERROR("MeshImporter: {} has no geometry", path);
		return std::nullopt;
	}
	if (builder.get_embedded_texture_count() > 0) {
		AQUILA_LOG_WARNING("MeshImporter: {} keeps {} textures inside the file, they aren't loaded yet", path,
						   builder.get_embedded_texture_count());
	}

	AQUILA_LOG_INFO("MeshImporter: {} - {} parts, {} nodes, {} materials", path, model.parts.size(), model.nodes.size(),
					model.materials.size());
	return model;
}

std::vector<ModelInstance> compute_model_instances(const Model &model) {
	std::vector<ModelInstance> instances;
	std::vector<Mat4> world(model.nodes.size(), Mat4(1.F));
	for (Usize i = 0; i < model.nodes.size(); ++i) {
		const ModelNode &node = model.nodes[i];
		const Mat4 local =
			glm::translate(Mat4(1.F), node.position) * glm::toMat4(node.rotation) * glm::scale(Mat4(1.F), node.scale);
		world[i] = world[i] * local;
		for (Uint32 child : node.children) {
			if (child < world.size()) {
				world[child] = world[i];
			}
		}
		for (Uint32 part : node.meshes) {
			if (part < model.parts.size()) {
				instances.push_back({ .part = part, .transform = world[i] });
			}
		}
	}
	return instances;
}
}
