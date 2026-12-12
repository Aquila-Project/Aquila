#include "Assets/AssetTypes.h"

#include "Aquila/Foundation/Macros.h"
#include "Aquila/Foundation/Serialization/BinaryReader.h"
#include "Aquila/Foundation/Serialization/BinaryWriter.h"
#include "Aquila/GFX/GfxTexture.h"
#include "Aquila/Graphics/Assets/GraphicsAssets.h"
#include "Aquila/Graphics/Texture/MipChain.h"
#include "Aquila/Graphics/Texture/TextureLoader.h"
#include "Aquila/Platform/Filesystem/VirtualFileSystem.h"

namespace Aquila::Graphics {

namespace {

/// What the Imported folder holds for a texture, and what read() hands to the upload.
struct DecodedTexture {
	Texture::MipChain image;
	Vec4 average = Vec4(1.F);
};

bool is_srgb(const Assets::AssetKey &key) {
	return key.variant == "srgb";
}

Vec4 average_of(const Texture::MipChain &image, bool srgb) {
	const std::vector<Uint8> &smallest = image.levels.back();
	Vec4 average(1.F);
	for (int c = 0; c < 4; ++c) {
		const Uint8 value = smallest[static_cast<Usize>(c)];
		average[c] = srgb && c < 3 ? Texture::srgb_to_linear(value) : static_cast<F32>(value) / 255.F;
	}
	return average;
}

Option<std::vector<Uint8>> import_texture(const Assets::AssetKey &key, std::vector<std::string> &) {
	const Option<std::vector<Uint8>> file = Platform::Filesystem::VirtualFileSystem::get()->read_file(key.path);
	if (!file) {
		AQUILA_LOG_WARNING("Texture: can't read '{}'", key.path);
		return std::nullopt;
	}
	const Texture::TextureLoader::RawImageData image = Texture::TextureLoader().load_from_memory(*file);
	if (!image.is_valid()) {
		AQUILA_LOG_WARNING("Texture: can't decode '{}'", key.path);
		return std::nullopt;
	}
	const Texture::MipChain chain =
		Texture::build_mip_chain(image.pixels.get(), image.width, image.height,
								 is_srgb(key) ? Texture::MipFilter::BoxSrgb : Texture::MipFilter::Box);

	Foundation::BinaryWriter writer;
	writer.u32(chain.width);
	writer.u32(chain.height);
	writer.value(average_of(chain, is_srgb(key)));
	writer.u32(static_cast<Uint32>(chain.levels.size()));
	for (const std::vector<Uint8> &level : chain.levels) {
		writer.array(std::span<const Uint8>(level));
	}
	return writer.take();
}

Ref<void> read_texture(const Assets::AssetKey &, std::span<const Uint8> bytes) {
	Foundation::BinaryReader reader(bytes);
	auto decoded = std::make_shared<DecodedTexture>();
	Uint32 level_count = 0;
	if (!reader.u32(decoded->image.width) || !reader.u32(decoded->image.height) || !reader.value(decoded->average) ||
		!reader.u32(level_count) || level_count == 0) {
		return nullptr;
	}
	decoded->image.levels.resize(level_count);
	for (std::vector<Uint8> &level : decoded->image.levels) {
		if (!reader.array(level)) {
			return nullptr;
		}
	}
	return decoded;
}

Ref<void> upload_texture(GFX::GfxContext &ctx, const Assets::AssetKey &key, const Ref<void> &value) {
	const DecodedTexture &decoded = *std::static_pointer_cast<DecodedTexture>(value);
	Ref<GFX::GfxTexture> texture = Texture::upload_mip_chain(
		ctx, decoded.image, is_srgb(key) ? RHI::TextureFormat::RgbA8Srgb : RHI::TextureFormat::RGBA8,
		RHI::SamplerDesc::texture2_d(static_cast<F32>(decoded.image.levels.size())), key.path);
	if (!texture) {
		return nullptr;
	}
	return std::make_shared<TextureAsset>(TextureAsset{ .texture = std::move(texture), .average = decoded.average });
}

}

Assets::AssetType texture_asset_type(GFX::GfxContext &ctx) {
	return {
		.id = std::string(TEXTURE_ASSET),
		.version = 1,
		.extensions = { ".png", ".jpg", ".jpeg", ".tga", ".bmp" },
		.default_variant = "srgb",
		.label = "Textures",
		.import = import_texture,
		.read = read_texture,
		.finish = [&ctx](const Assets::AssetKey &key,
						 const Ref<void> &value) { return upload_texture(ctx, key, value); },
		.summarize = {},
		.generated = false,
		.parent = {},
		.extract = {},
		.needs = {},
	};
}

}
