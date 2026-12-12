#include "Aquila/Graphics/Resources/MeshSource.h"

#include "Aquila/Foundation/Text/StringUtils.h"
#include "Aquila/Graphics/Assets/GraphicsAssets.h"
#include "Aquila/Graphics/Resources/ProceduralMeshes.h"

#include <charconv>

namespace Aquila::Graphics::Resources {

MeshSource MeshSource::procedural(std::string generator, MeshParams params) {
	return {
		.kind = MeshSourceKind::Procedural,
		.generator = std::move(generator),
		.params = std::move(params),
		.path = {},
		.mesh_index = std::nullopt,
	};
}

MeshSource MeshSource::asset(std::string path, Option<Uint32> mesh_index) {
	return {
		.kind = MeshSourceKind::Asset,
		.generator = {},
		.params = {},
		.path = std::move(path),
		.mesh_index = mesh_index,
	};
}

Option<MeshSource> MeshSource::from_legacy_path(std::string_view path) {
	constexpr std::string_view K_SCHEME = "procedural://";
	if (path.empty()) {
		return std::nullopt;
	}
	if (!path.starts_with(K_SCHEME)) {
		return asset(std::string(path));
	}
	path.remove_prefix(K_SCHEME.size());

	std::vector<std::string_view> parts;
	for (Usize start = 0; start <= path.size();) {
		const Usize end = std::min(path.find('/', start), path.size());
		parts.push_back(path.substr(start, end - start));
		start = end + 1;
	}

	const MeshGenerator *generator = MeshGenerators::instance().find(parts.front());
	if (generator == nullptr) {
		return std::nullopt;
	}

	MeshParams params;
	for (Usize i = 1; i < parts.size() && i - 1 < generator->params.size(); ++i) {
		F32 value = 0.F;
		const auto [ptr, error] = std::from_chars(parts[i].data(), parts[i].data() + parts[i].size(), value);
		if (error != std::errc{}) {
			return std::nullopt;
		}
		params[generator->params[i - 1].name] = value;
	}

	if (generator->id == "cube") {
		auto size = params.find("size");
		params["size"] = size != params.end() ? size->second * 2.F : 2.F;
	}
	return procedural(generator->id, std::move(params));
}

Assets::AssetKey MeshSource::to_key() const {
	switch (kind) {
	case MeshSourceKind::Procedural: {
		std::string variant;
		for (const auto &[name, value] : MeshGenerators::instance().resolve(generator, params).value_or(params)) {
			variant += std::format("{}{}={}", variant.empty() ? "" : ";", name, value);
		}
		return { .type = std::string(PROCEDURAL_MESH_ASSET), .path = generator, .variant = std::move(variant) };
	}
	case MeshSourceKind::Asset:
		if (mesh_index) {
			return { .type = std::string(MODEL_PART_ASSET), .path = path, .variant = std::to_string(*mesh_index) };
		}
		return { .type = std::string(MESH_ASSET), .path = path, .variant = {} };
	case MeshSourceKind::None:
		break;
	}
	return {};
}

Option<MeshSource> MeshSource::from_key(const Assets::AssetKey &key) {
	if (key.type == MESH_ASSET) {
		return asset(key.path);
	}
	if (key.type == MODEL_PART_ASSET) {
		Uint32 index = 0;
		const char *end = key.variant.data() + key.variant.size();
		if (key.variant.empty() || std::from_chars(key.variant.data(), end, index).ptr != end) {
			return std::nullopt;
		}
		return asset(key.path, index);
	}
	if (key.type == PROCEDURAL_MESH_ASSET) {
		MeshParams params;
		for (const std::string &pair : Foundation::split(key.variant, ';')) {
			const Usize equals = pair.find('=');
			F32 value = 0.F;
			if (equals != std::string::npos &&
				std::from_chars(pair.data() + equals + 1, pair.data() + pair.size(), value).ec == std::errc{}) {
				params[pair.substr(0, equals)] = value;
			}
		}
		return procedural(key.path, std::move(params));
	}
	return std::nullopt;
}

std::string MeshSource::describe() const {
	switch (kind) {
	case MeshSourceKind::Procedural:
		return generator;
	case MeshSourceKind::Asset: {
		const std::string file = std::filesystem::path(path).filename().string();
		return mesh_index ? std::format("{} #{}", file, *mesh_index) : file;
	}
	case MeshSourceKind::None:
		break;
	}
	return "mesh";
}

}
