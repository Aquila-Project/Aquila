#include "Aquila/Graphics/Resources/LitMaterialMapping.h"

#include "Aquila/Foundation/SharedConstants.h"

namespace Aquila::Graphics::Resources {

namespace {

bool is_black(const Vec3 &color) {
	return std::abs(color.r) < SharedConstants::IMPORTED_EMISSIVE_BLACK &&
		std::abs(color.g) < SharedConstants::IMPORTED_EMISSIVE_BLACK &&
		std::abs(color.b) < SharedConstants::IMPORTED_EMISSIVE_BLACK;
}

bool set_texture(MaterialData &data, const char *parameter, const Option<std::string> &path) {
	if (path) {
		data.values[parameter] = TextureReference{ .path = *path };
	}
	return path.has_value();
}

void set_blend_mode(MaterialData &data, const ModelFileMaterial &material) {
	if (!material.alpha_mode) {
		if (material.base_color && material.base_color->a < 1.F) {
			data.blend_mode = BlendMode::Transparent;
		}
		return;
	}
	switch (*material.alpha_mode) {
	case ModelFileAlphaMode::Opaque:
		break;
	case ModelFileAlphaMode::Mask:
		data.blend_mode = BlendMode::Masked;
		data.alpha_cutoff = material.alpha_cutoff.value_or(data.alpha_cutoff);
		break;
	case ModelFileAlphaMode::Blend:
		data.blend_mode = BlendMode::Transparent;
		break;
	}
}

}

MaterialData to_lit_material(const ModelFileMaterial &material) {
	MaterialData data;
	if (material.base_color) {
		data.values["baseColor"] = *material.base_color;
	}
	if (material.metallic) {
		data.values["metallic"] = *material.metallic;
	}
	if (material.roughness) {
		data.values["roughness"] = *material.roughness;
	}
	if (material.emissive_color && !is_black(*material.emissive_color)) {
		data.values["emissiveColor"] = *material.emissive_color;
		data.values["emissiveIntensity"] =
			SharedConstants::IMPORTED_EMISSIVE_NITS * material.emissive_strength.value_or(1.F);
	}
	data.double_sided = material.double_sided.value_or(data.double_sided);
	set_blend_mode(data, material);

	set_texture(data, "baseColorMap", material.base_color_texture);
	if (set_texture(data, "normalMap", material.normal_texture) && material.normal_scale) {
		data.values["normalStrength"] = *material.normal_scale;
	}
	set_texture(data, "metallicRoughnessMap", material.metallic_roughness_texture);
	if (set_texture(data, "occlusionMap", material.occlusion_texture) && material.occlusion_strength) {
		data.values["occlusionStrength"] = *material.occlusion_strength;
	}
	set_texture(data, "emissiveMap", material.emissive_texture);
	return data;
}

}
