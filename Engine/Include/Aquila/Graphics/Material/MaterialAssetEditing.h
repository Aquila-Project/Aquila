#ifndef AQUILA_GRAPHICS_MATERIAL_ASSET_EDITING_H
#define AQUILA_GRAPHICS_MATERIAL_ASSET_EDITING_H

#include "Aquila/Graphics/Material/Material.h"

namespace Aquila::GFX {
class GfxContext;
}

namespace Aquila::Graphics {

/// The material the .aqmat at `path` makes from `data`: built with MaterialFactory::create_with_fallback, named after
/// the file and knowing its path. Main thread.
[[nodiscard]] Ref<Material> build_material_asset(GFX::GfxContext &ctx, const std::string &path,
												 const MaterialData &data);

/// Saves `data` to the .aqmat at `path` and gives it to everyone using the asset: applied to the shared material when
/// only values changed, a new material when the shader, double sided or blend mode did (every AssetRef gets it).
/// Main thread.
/// @return the asset's material from now on
Ref<Material> edit_material_asset(GFX::GfxContext &ctx, const std::string &path, const MaterialData &data);

}

#endif
