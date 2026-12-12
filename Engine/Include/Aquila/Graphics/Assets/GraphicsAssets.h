#ifndef AQUILA_GRAPHICS_ASSETS_GRAPHICS_ASSETS_H
#define AQUILA_GRAPHICS_ASSETS_GRAPHICS_ASSETS_H

#include "Aquila/Assets/AssetKey.h"
#include "Aquila/Foundation/Registration.h"

namespace Aquila::Assets {
class AssetLibrary;
}

namespace Aquila::GFX {
class GfxContext;
class GfxTexture;
}

namespace Aquila::Graphics {

struct MaterialData;

/// The asset types Graphics registers. A texture is a Graphics::TextureAsset, a material a Graphics::Material, a model
/// a Resources::Model, the three mesh types (MeshSource::to_key) a Resources::Mesh and a model material a
/// Graphics::Material.
inline constexpr std::string_view TEXTURE_ASSET = "texture";
inline constexpr std::string_view MATERIAL_ASSET = "material";
inline constexpr std::string_view MODEL_ASSET = "model";
inline constexpr std::string_view MODEL_PART_ASSET = "model part";
inline constexpr std::string_view MODEL_MATERIAL_ASSET = "model material";
inline constexpr std::string_view MESH_ASSET = "mesh";
inline constexpr std::string_view PROCEDURAL_MESH_ASSET = "procedural mesh";

/// An image file uploaded with all its mip levels.
struct TextureAsset {
	Ref<GFX::GfxTexture> texture;
	/// Average color, linear (sRGB images are decoded first).
	Vec4 average = Vec4(1.F);
};

/// `srgb` for color images (decoded to linear by the sampler), not for data (normals, roughness, masks). The same file
/// can be loaded both ways.
[[nodiscard]] Assets::AssetKey texture_key(std::string path, bool srgb);
/// An .aqmat file.
[[nodiscard]] Assets::AssetKey material_key(std::string path);
/// A model file split into its nodes, parts and materials.
[[nodiscard]] Assets::AssetKey model_key(std::string path);
/// One of a model's materials, built once and shared by every part and entity using it. `index` into
/// Model::materials; nullopt = the standard material, for parts the file gives none.
[[nodiscard]] Assets::AssetKey model_material_key(std::string path, Option<Uint32> index);
/// The keys of every texture `data` uses, with the color space its parameter name asks for: the same keys a Material
/// built from it loads.
[[nodiscard]] std::vector<Assets::AssetKey> texture_keys_of(const MaterialData &data);

/// What the Imported folder knows about a model file without loading it, from read_model_summary().
struct ModelSummary {
	Uint32 nodes = 0;
	/// Parts as the file places them: a part used by several nodes counts once per node.
	Uint32 instances = 0;
	Uint32 materials = 0;
	/// Different texture files its materials use.
	Uint32 textures = 0;
	/// Unique positions (MeshSurface::positions), summed over the instances.
	Uint64 vertices = 0;
	Uint64 triangles = 0;
};

/// The model at `path` as its last import counted it: a small read, nothing is loaded or imported. Main thread.
/// Nullopt until the model is in the Imported folder (and in games, which have none).
[[nodiscard]] Option<ModelSummary> read_model_summary(const std::string &path);

/// Registers every Graphics asset type with `library`. Textures and materials need `ctx` (they upload and build on the
/// main thread); without it only the model and mesh types are registered, for tests that never draw.
[[nodiscard]] std::vector<Foundation::Registration> add_graphics_asset_types(Assets::AssetLibrary &library,
																			 GFX::GfxContext *ctx);

}

#endif
