#include "Resources/Assimp/AssimpMaterialReader.h"

#include "Aquila/Foundation/Text/StringUtils.h"
#include "assimp/GltfMaterial.h"

namespace Aquila::Graphics::Resources {

AssimpMaterialReader::AssimpMaterialReader(const aiScene &scene, const std::string &path)
	: m_scene(scene), m_directory(std::filesystem::path(path).parent_path().generic_string()),
	  m_uris_encoded(path.ends_with(".gltf") || path.ends_with(".glb")) {}

ModelFileMaterial AssimpMaterialReader::read(const aiMaterial &material) {
	const auto read_float = [&material](const char *key, Uint32 type, Uint32 index) -> Option<F32> {
		ai_real value = 0.F;
		return material.Get(key, type, index, value) == AI_SUCCESS ? Option<F32>(value) : std::nullopt;
	};

	ModelFileMaterial out;
	const std::string_view name = material.GetName().C_Str();
	out.name = name == AI_DEFAULT_MATERIAL_NAME ? std::string() : std::string(name);

	if (aiColor4D base; material.Get(AI_MATKEY_BASE_COLOR, base) == AI_SUCCESS) {
		out.base_color = Vec4(base.r, base.g, base.b, base.a);
	} else if (aiColor3D diffuse; material.Get(AI_MATKEY_COLOR_DIFFUSE, diffuse) == AI_SUCCESS) {
		out.base_color = Vec4(diffuse.r, diffuse.g, diffuse.b, read_float(AI_MATKEY_OPACITY).value_or(1.F));
	}
	out.metallic = read_float(AI_MATKEY_METALLIC_FACTOR);
	out.roughness = read_float(AI_MATKEY_ROUGHNESS_FACTOR);
	if (aiColor3D emissive; material.Get(AI_MATKEY_COLOR_EMISSIVE, emissive) == AI_SUCCESS) {
		out.emissive_color = Vec3(emissive.r, emissive.g, emissive.b);
		out.emissive_strength = read_float(AI_MATKEY_EMISSIVE_INTENSITY);
	}
	if (Int32 two_sided = 0; material.Get(AI_MATKEY_TWOSIDED, two_sided) == AI_SUCCESS) {
		out.double_sided = two_sided != 0;
	}
	if (aiString mode; material.Get(AI_MATKEY_GLTF_ALPHAMODE, mode) == AI_SUCCESS) {
		const std::string_view mode_name = mode.C_Str();
		if (mode_name == "MASK") {
			out.alpha_mode = ModelFileAlphaMode::Mask;
			out.alpha_cutoff = read_float(AI_MATKEY_GLTF_ALPHACUTOFF);
		} else if (mode_name == "BLEND") {
			out.alpha_mode = ModelFileAlphaMode::Blend;
		} else {
			out.alpha_mode = ModelFileAlphaMode::Opaque;
		}
	}

	out.base_color_texture = texture_path(material, aiTextureType_BASE_COLOR, 0);
	if (!out.base_color_texture) {
		out.base_color_texture = texture_path(material, aiTextureType_DIFFUSE, 0);
	}
	out.normal_texture = texture_path(material, aiTextureType_NORMALS, 0);
	if (out.normal_texture) {
		out.normal_scale = read_float(AI_MATKEY_GLTF_TEXTURE_SCALE(aiTextureType_NORMALS, 0));
	}
	out.metallic_roughness_texture =
		texture_path(material, AI_MATKEY_GLTF_PBRMETALLICROUGHNESS_METALLICROUGHNESS_TEXTURE);
	out.occlusion_texture = texture_path(material, aiTextureType_LIGHTMAP, 0);
	if (out.occlusion_texture) {
		out.occlusion_strength = read_float(AI_MATKEY_GLTF_TEXTURE_STRENGTH(aiTextureType_LIGHTMAP, 0));
	}
	out.emissive_texture = texture_path(material, aiTextureType_EMISSIVE, 0);
	return out;
}

Option<std::string> AssimpMaterialReader::texture_path(const aiMaterial &material, aiTextureType type, Uint32 index) {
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

}
