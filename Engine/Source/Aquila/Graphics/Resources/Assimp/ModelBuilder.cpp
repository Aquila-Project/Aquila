#include "Resources/Assimp/ModelBuilder.h"

#include "Aquila/Foundation/Text/StringUtils.h"
#include "Resources/Assimp/MeshConversion.h"
#include "assimp/GltfMaterial.h"

namespace Aquila::Graphics::Resources {

namespace {

constexpr F32 K_EMISSIVE_NITS = 500.F;

bool has_meshes(const aiNode &node) {
	if (node.mNumMeshes > 0) {
		return true;
	}
	for (Uint32 i = 0; i < node.mNumChildren; i++) {
		if (has_meshes(*node.mChildren[i])) {
			return true;
		}
	}
	return false;
}

}

ModelBuilder::ModelBuilder(const aiScene &scene, const std::string &path)
	: m_scene(scene), m_directory(std::filesystem::path(path).parent_path().generic_string()),
	  m_uris_encoded(path.ends_with(".gltf") || path.ends_with(".glb")) {
	m_model.path = path;
}

Model ModelBuilder::build() {
	for (Uint32 i = 0; i < m_scene.mNumMaterials; i++) {
		const aiMaterial &material = *m_scene.mMaterials[i];
		const std::string_view name = material.GetName().C_Str();
		m_model.materials.push_back({
			.name = name == AI_DEFAULT_MATERIAL_NAME ? std::string() : std::string(name),
			.data = to_material(material),
		});
	}
	add_node(*m_scene.mRootNode, aiMatrix4x4(), false);
	return std::move(m_model);
}

Uint32 ModelBuilder::add_node(const aiNode &node, const aiMatrix4x4 &parent_world, bool parent_mirrored) {
	const aiMatrix4x4 world = parent_world * node.mTransformation;
	const bool mirrored = world.Determinant() < 0.F;
	const aiMatrix4x4 local =
		(parent_mirrored ? aiMatrix4x4() : x_mirror()) * node.mTransformation * (mirrored ? aiMatrix4x4() : x_mirror());
	aiVector3D scale;
	aiQuaternion rotation;
	aiVector3D position;
	local.Decompose(scale, rotation, position);

	const auto index = static_cast<Uint32>(m_model.nodes.size());
	m_model.nodes.push_back({
		.name = node.mName.C_Str(),
		.position = Vec3(position.x, position.y, position.z),
		.rotation = Quaternion(rotation.w, rotation.x, rotation.y, rotation.z),
		.scale = Vec3(scale.x, scale.y, scale.z),
		.meshes = {},
		.children = {},
	});
	for (Uint32 i = 0; i < node.mNumMeshes; i++) {
		const Uint32 part = add_part(node.mMeshes[i], mirrored);
		m_model.nodes[index].meshes.push_back(part);
	}
	for (Uint32 i = 0; i < node.mNumChildren; i++) {
		if (has_meshes(*node.mChildren[i])) {
			const Uint32 child = add_node(*node.mChildren[i], world, mirrored);
			m_model.nodes[index].children.push_back(child);
		}
	}
	return index;
}

Uint32 ModelBuilder::add_part(Uint32 mesh_index, bool mirrored) {
	const auto [it, added] = m_parts.try_emplace({ mesh_index, mirrored }, static_cast<Uint32>(m_model.parts.size()));
	if (!added) {
		return it->second;
	}
	const aiMesh &mesh = *m_scene.mMeshes[mesh_index];
	MeshData data;
	append_mesh(mesh, make_node_transform(mirrored ? x_mirror() : aiMatrix4x4()), data);
	MeshSource source = MeshSource::asset(m_model.path, it->second);
	auto part_mesh = std::make_unique<Mesh>(source.describe());
	part_mesh->set_data(std::move(data), std::move(source));
	m_model.parts.push_back({
		.name = mesh.mName.C_Str(),
		.material = mesh.mMaterialIndex < m_scene.mNumMaterials ? Option<Uint32>(mesh.mMaterialIndex) : std::nullopt,
		.mesh = std::move(part_mesh),
	});
	return it->second;
}

Option<std::string> ModelBuilder::texture_path(const aiMaterial &material, aiTextureType type, Uint32 index) {
	aiString file;
	if (material.GetTexture(type, index, &file) != AI_SUCCESS || file.length == 0) {
		return std::nullopt;
	}
	if (m_scene.GetEmbeddedTexture(file.C_Str()) != nullptr) {
		m_embedded.insert(file.C_Str());
		return std::nullopt;
	}
	std::string name = m_uris_encoded ? Foundation::percent_decode(file.C_Str()) : std::string(file.C_Str());
	std::ranges::replace(name, '\\', '/');
	return (std::filesystem::path(m_directory) / name).lexically_normal().generic_string();
}

MaterialData ModelBuilder::to_material(const aiMaterial &material) {
	MaterialData data;
	const auto read = [&material](const char *key, Uint32 type, Uint32 index) -> Option<F32> {
		ai_real value = 0.F;
		return material.Get(key, type, index, value) == AI_SUCCESS ? Option<F32>(value) : std::nullopt;
	};
	const auto texture = [this, &material, &data](const char *parameter, aiTextureType type, Uint32 index) {
		Option<std::string> path = texture_path(material, type, index);
		if (path) {
			data.values[parameter] = TextureReference{ .path = std::move(*path) };
		}
		return path.has_value();
	};

	F32 alpha = 1.F;
	if (aiColor4D base; material.Get(AI_MATKEY_BASE_COLOR, base) == AI_SUCCESS) {
		alpha = base.a;
		data.values["baseColor"] = Vec4(base.r, base.g, base.b, base.a);
	} else if (aiColor3D diffuse; material.Get(AI_MATKEY_COLOR_DIFFUSE, diffuse) == AI_SUCCESS) {
		alpha = read(AI_MATKEY_OPACITY).value_or(1.F);
		data.values["baseColor"] = Vec4(diffuse.r, diffuse.g, diffuse.b, alpha);
	}
	if (Option<F32> metallic = read(AI_MATKEY_METALLIC_FACTOR)) {
		data.values["metallic"] = *metallic;
	}
	if (Option<F32> roughness = read(AI_MATKEY_ROUGHNESS_FACTOR)) {
		data.values["roughness"] = *roughness;
	}
	if (aiColor3D emissive; material.Get(AI_MATKEY_COLOR_EMISSIVE, emissive) == AI_SUCCESS && !emissive.IsBlack()) {
		data.values["emissiveColor"] = Vec3(emissive.r, emissive.g, emissive.b);
		data.values["emissiveIntensity"] = K_EMISSIVE_NITS * read(AI_MATKEY_EMISSIVE_INTENSITY).value_or(1.F);
	}

	if (Int32 two_sided = 0; material.Get(AI_MATKEY_TWOSIDED, two_sided) == AI_SUCCESS) {
		data.double_sided = two_sided != 0;
	}
	if (aiString mode; material.Get(AI_MATKEY_GLTF_ALPHAMODE, mode) == AI_SUCCESS) {
		const std::string_view name = mode.C_Str();
		if (name == "MASK") {
			data.blend_mode = BlendMode::Masked;
			data.alpha_cutoff = read(AI_MATKEY_GLTF_ALPHACUTOFF).value_or(data.alpha_cutoff);
		} else if (name == "BLEND") {
			data.blend_mode = BlendMode::Transparent;
		}
	} else if (alpha < 1.F) {
		data.blend_mode = BlendMode::Transparent;
	}

	if (!texture("baseColorMap", aiTextureType_BASE_COLOR, 0)) {
		texture("baseColorMap", aiTextureType_DIFFUSE, 0);
	}
	if (texture("normalMap", aiTextureType_NORMALS, 0)) {
		if (Option<F32> scale = read(AI_MATKEY_GLTF_TEXTURE_SCALE(aiTextureType_NORMALS, 0))) {
			data.values["normalStrength"] = *scale;
		}
	}
	texture("metallicRoughnessMap", AI_MATKEY_GLTF_PBRMETALLICROUGHNESS_METALLICROUGHNESS_TEXTURE);
	if (texture("occlusionMap", aiTextureType_LIGHTMAP, 0)) {
		if (Option<F32> strength = read(AI_MATKEY_GLTF_TEXTURE_STRENGTH(aiTextureType_LIGHTMAP, 0))) {
			data.values["occlusionStrength"] = *strength;
		}
	}
	texture("emissiveMap", aiTextureType_EMISSIVE, 0);
	return data;
}

}
