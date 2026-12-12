#include "Resources/Assimp/AssimpModelReader.h"

#include "Aquila/Foundation/Macros.h"
#include "Aquila/Foundation/Math/Math.h"
#include "Aquila/Foundation/SharedConstants.h"
#include "Aquila/Platform/Filesystem/VirtualFileSystem.h"
#include "Resources/Assimp/AssimpMaterialReader.h"
#include "Resources/Assimp/VfsIOSystem.h"
#include "assimp/Importer.hpp"
#include "assimp/postprocess.h"

namespace Aquila::Graphics::Resources {

namespace {

using Platform::Filesystem::VirtualFileSystem;

Vec3 to_vec3(const aiVector3D &v) {
	return { v.x, v.y, v.z };
}

Mat4 to_mat4(const aiMatrix4x4 &matrix) {
	Mat4 out(1.F);
	for (Uint32 row = 0; row < 4; ++row) {
		for (Uint32 column = 0; column < 4; ++column) {
			out[column][row] = matrix[row][column];
		}
	}
	return out;
}

ModelFileMesh to_mesh(const aiMesh &mesh, Uint32 material_count) {
	ModelFileMesh out;
	out.name = mesh.mName.C_Str();
	out.positions.reserve(mesh.mNumVertices);
	for (Uint32 i = 0; i < mesh.mNumVertices; ++i) {
		out.positions.push_back(to_vec3(mesh.mVertices[i]));
	}
	if (mesh.HasNormals()) {
		out.normals.reserve(mesh.mNumVertices);
		for (Uint32 i = 0; i < mesh.mNumVertices; ++i) {
			out.normals.push_back(to_vec3(mesh.mNormals[i]));
		}
	}
	if (mesh.HasTextureCoords(0)) {
		out.uvs.reserve(mesh.mNumVertices);
		for (Uint32 i = 0; i < mesh.mNumVertices; ++i) {
			out.uvs.emplace_back(mesh.mTextureCoords[0][i].x, mesh.mTextureCoords[0][i].y);
		}
	}
	if (mesh.HasTangentsAndBitangents() && mesh.HasNormals()) {
		out.tangents.reserve(mesh.mNumVertices);
		for (Uint32 i = 0; i < mesh.mNumVertices; ++i) {
			const Vec3 tangent = to_vec3(mesh.mTangents[i]);
			const Vec3 side = Math::cross(out.normals[i], tangent);
			const F32 w = Math::dot(side, to_vec3(mesh.mBitangents[i])) < 0.F ? -1.F : 1.F;
			out.tangents.emplace_back(tangent, w);
		}
	}
	out.indices.reserve(static_cast<Usize>(mesh.mNumFaces) * 3);
	for (Uint32 i = 0; i < mesh.mNumFaces; ++i) {
		const aiFace &face = mesh.mFaces[i];
		if (face.mNumIndices == 3) {
			out.indices.insert(out.indices.end(), face.mIndices, face.mIndices + 3);
		}
	}
	if (mesh.mMaterialIndex < material_count) {
		out.material = mesh.mMaterialIndex;
	}
	return out;
}

Uint32 add_node(const aiNode &node, std::vector<ModelFileNode> &nodes) {
	const auto index = static_cast<Uint32>(nodes.size());
	nodes.push_back({
		.name = node.mName.C_Str(),
		.transform = to_mat4(node.mTransformation),
		.meshes = std::vector<Uint32>(node.mMeshes, node.mMeshes + node.mNumMeshes),
		.children = {},
	});
	for (Uint32 i = 0; i < node.mNumChildren; ++i) {
		const Uint32 child = add_node(*node.mChildren[i], nodes);
		nodes[index].children.push_back(child);
	}
	return index;
}

}

std::vector<std::string> AssimpModelReader::get_extensions() const {
	return { ".gltf", ".glb", ".obj", ".fbx" };
}

Option<ModelFile> AssimpModelReader::read(const std::string &path) const {
	const Int64 file_size = VirtualFileSystem::get()->get_file_size(path);
	if (file_size < 0) {
		AQUILA_LOG_ERROR("AssimpModelReader: can't open {}", path);
		return std::nullopt;
	}
	if (file_size == 0) {
		AQUILA_LOG_ERROR("AssimpModelReader: {} is empty", path);
		return std::nullopt;
	}

	Uint32 flags = aiProcess_Triangulate | aiProcess_JoinIdenticalVertices | aiProcess_ImproveCacheLocality;
	if (file_size < SharedConstants::MODEL_IMPORT_FULL_PROCESSING_LIMIT) {
		flags |= aiProcess_GenSmoothNormals | aiProcess_GenUVCoords;
	}

	Assimp::Importer importer;
	std::vector<std::string> opened;
	importer.SetIOHandler(new VfsIOSystem(&opened));
	const aiScene *scene = importer.ReadFile(path, flags);
	if (scene == nullptr || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) != 0U || scene->mRootNode == nullptr) {
		AQUILA_LOG_ERROR("AssimpModelReader: can't read {}: {}", path, importer.GetErrorString());
		return std::nullopt;
	}

	ModelFile file;
	std::erase(opened, path);
	file.files_read = std::move(opened);
	AssimpMaterialReader materials(*scene, path);
	for (Uint32 i = 0; i < scene->mNumMaterials; ++i) {
		file.materials.push_back(materials.read(*scene->mMaterials[i]));
	}
	file.embedded_textures = materials.get_embedded_texture_count();
	for (Uint32 i = 0; i < scene->mNumMeshes; ++i) {
		file.meshes.push_back(to_mesh(*scene->mMeshes[i], scene->mNumMaterials));
	}
	add_node(*scene->mRootNode, file.nodes);
	return file;
}

}
