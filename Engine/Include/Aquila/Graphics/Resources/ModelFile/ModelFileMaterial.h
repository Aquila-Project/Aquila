#ifndef AQUILA_GRAPHICS_RESOURCES_MODEL_FILE_MATERIAL_H
#define AQUILA_GRAPHICS_RESOURCES_MODEL_FILE_MATERIAL_H

#include "Aquila/Foundation/Math/MathTypes.h"
#include "Aquila/Foundation/PrimitiveTypes.h"
#include "Aquila/Graphics/Resources/ModelFile/ModelFileAlphaMode.h"

namespace Aquila::Graphics::Resources {

struct ModelFileMaterial {
	std::string name;
	Option<Vec4> base_color;
	Option<F32> metallic;
	Option<F32> roughness;
	Option<Vec3> emissive_color;
	Option<F32> emissive_strength;
	Option<bool> double_sided;
	Option<ModelFileAlphaMode> alpha_mode;
	Option<F32> alpha_cutoff;
	Option<F32> normal_scale;
	Option<F32> occlusion_strength;
	Option<std::string> base_color_texture;
	Option<std::string> normal_texture;
	Option<std::string> metallic_roughness_texture;
	Option<std::string> occlusion_texture;
	Option<std::string> emissive_texture;
};

}

#endif
