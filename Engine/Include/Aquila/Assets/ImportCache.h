#ifndef AQUILA_ASSETS_IMPORT_CACHE_H
#define AQUILA_ASSETS_IMPORT_CACHE_H

#include "Aquila/Assets/AssetKey.h"
#include "Aquila/Assets/FileStamp.h"

#include "json.hpp"

namespace Aquila::Assets {

/// What an import made, with the stamps of every file it read (the source first).
struct ImportedAsset {
	std::vector<Uint8> bytes;
	std::vector<FileStamp> sources;
	/// AssetType::summarize's result, null when the type has none. read() leaves it null, see read_summary().
	nlohmann::ordered_json summary;
};

/// The Imported folder: one file per imported key, holding what the import made and the stamps of the files it read.
/// An entry is only used while all those files are unchanged and the type's version is the one that wrote it. A file
/// whose type summarizes also gets "<file>.aqimport" next to the source file itself (not in the folder): readable
/// JSON, committed with the project, only rewritten when its content changes.
///
/// Entries mirror the tree the folder sits in: with "/project/Imported", "/project/Content/rock.glb" as a model is
/// "/project/Imported/Content/rock.glb.model.aqcache" (type id, variant if any, then ".aqcache":
/// "brick.png.texture.srgb.aqcache"). Every file in there is local cache, nothing to worry about.
/// Files from elsewhere keep their whole path ("/project/Imported/resources/..."). Deleting the folder is always safe.
/// Thread safe, jobs read and write at once.
class ImportCache {
  public:
	/// `directory` is a VFS folder, "/project/Imported". It's created by the first write, with a .gitignore inside.
	explicit ImportCache(std::string directory);

	/// Nullopt when there's no entry or it's out of date.
	[[nodiscard]] Option<ImportedAsset> read(const AssetKey &key, Uint32 version) const;
	/// read() without loading the bytes.
	[[nodiscard]] bool is_fresh(const AssetKey &key, Uint32 version) const;
	/// The summary in `key`'s .aqimport, only while the entry is up to date. Nullopt when it's out of date, the file
	/// is missing or it was written for another type.
	[[nodiscard]] Option<nlohmann::ordered_json> read_summary(const AssetKey &key, Uint32 version) const;
	/// Writes `key`'s .aqimport, only for files in the tree the folder sits in (the project) and only when the
	/// content differs, so a reimport on another machine doesn't change a committed file.
	bool write_summary(const AssetKey &key, const nlohmann::ordered_json &summary) const;
	/// Replaces the entry in one step, so a reader never sees half of it.
	bool write(const AssetKey &key, Uint32 version, const ImportedAsset &asset) const;
	/// Forgets every entry made from `path`, of any type and variant.
	void remove(const std::string &path) const;

	[[nodiscard]] const std::string &get_directory() const { return m_directory; }
	[[nodiscard]] std::string entry_path(const AssetKey &key) const;
	/// Where `path`'s summary lives: next to it, "/project/Content/rock.glb.aqimport".
	[[nodiscard]] static std::string summary_path(const std::string &path) { return path + ".aqimport"; }

  private:
	/// `path` (a VFS path) inside the folder, without any extension added.
	[[nodiscard]] std::string mirror_path(const std::string &path) const;

	std::string m_directory;
	/// The folder the Imported folder sits in ("/project"), what entries are relative to.
	std::string m_base;
};

}

#endif
