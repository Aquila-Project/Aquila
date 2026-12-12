#ifndef AQUILA_GRAPHICS_ASSETS_ASSET_TYPES_H
#define AQUILA_GRAPHICS_ASSETS_ASSET_TYPES_H

#include "Aquila/Assets/AssetType.h"

namespace Aquila::GFX {
class GfxContext;
}

namespace Aquila::Graphics {

/// Decodes the image with every mip level (filtered in linear for "srgb"), cached; uploads on the main thread.
[[nodiscard]] Assets::AssetType texture_asset_type(GFX::GfxContext &ctx);
/// Reads the .aqmat on a job, builds the Material on the main thread.
[[nodiscard]] Assets::AssetType material_asset_type(GFX::GfxContext &ctx);
/// import_model(), cached: nodes, parts and materials.
[[nodiscard]] Assets::AssetType model_asset_type();
/// One of a loaded model's materials (model_material_key), built on the main thread when the model is ready.
[[nodiscard]] Assets::AssetType model_material_asset_type(GFX::GfxContext &ctx);
/// One part of a loaded model, the variant is its index.
[[nodiscard]] Assets::AssetType model_part_asset_type();
/// import_mesh(), cached: the whole file merged into one centred mesh.
[[nodiscard]] Assets::AssetType mesh_asset_type();
/// MeshGenerators, generated on the main thread.
[[nodiscard]] Assets::AssetType procedural_mesh_asset_type();

}

#endif
