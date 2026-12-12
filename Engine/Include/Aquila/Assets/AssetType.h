#ifndef AQUILA_ASSETS_ASSET_TYPE_H
#define AQUILA_ASSETS_ASSET_TYPE_H

#include "Aquila/Assets/AssetKey.h"

#include "json.hpp"

namespace Aquila::Assets {

/// How one kind of asset is made, registered with AssetLibrary::add_type(). Engine modules and plugins register theirs
/// the same way.
///
/// A key of this type goes through: import (only for files that need converting, its result is cached in the
/// Imported folder), read, then finish. A sub-asset (`parent` set) is extracted from its parent instead.
struct AssetType {
	std::string id;
	/// Bump it when import() writes something different: entries the Imported folder got from an older version are
	/// imported again.
	Uint32 version = 1;
	/// The files it handles, with the dot (".png"). For AssetLibrary::import_folder() and reimport().
	std::vector<std::string> extensions;
	/// The variant import_folder() imports a file as.
	std::string default_variant;
	/// Plural noun for progress counts ("Textures"). Empty: still counted in the progress fraction, never listed or
	/// shown as a load of its own.
	std::string label;

	/// Job thread. The source file to the bytes read() gets, cached in the Imported folder. Add every other file it
	/// reads to `dependencies` (VFS paths) so the cache knows when to import again. Nullopt when it can't (log why).
	/// Not set: read() gets the file's own bytes.
	Delegate<Option<std::vector<Uint8>>(const AssetKey &key, std::vector<std::string> &dependencies)> import;
	/// Job thread. The bytes to the asset, null when it can't (log why).
	Delegate<Ref<void>(const AssetKey &key, std::span<const Uint8> bytes)> read;
	/// Main thread, optional, after read(): GPU uploads, anything that needs the main thread. Null when it can't.
	Delegate<Ref<void>(const AssetKey &key, const Ref<void> &value)> finish;
	/// Job thread, optional, only for types with import(). A small description of what read() made (counts for an
	/// inspector), saved in the "<file>.aqimport" next to the source so AssetLibrary::read_summary() never loads the
	/// asset. Keep it the same on every machine: the file is committed with the project.
	Delegate<nlohmann::ordered_json(const AssetKey &key, const Ref<void> &value)> summarize;

	/// The keys aren't files (procedural meshes): read() gets no bytes, nothing is cached or watched.
	bool generated = false;

	/// For a sub-asset: the type it's part of. The parent's key is { parent, key.path, "" }.
	std::string parent;
	/// Main thread. The part of the loaded parent `key` names, null when the parent has no such part.
	Delegate<Ref<void>(const AssetKey &key, const Ref<void> &parent)> extract;

	/// Main thread, optional, every time the asset gets a new value. The other assets it needs before it counts as
	/// complete (a model's parts and materials, a material's textures). The library loads them.
	Delegate<std::vector<AssetKey>(const AssetKey &key, const Ref<void> &value)> needs;
};

}

#endif
