#include "Aquila/Assets/ImportCache.h"

#include "Aquila/Foundation/Macros.h"
#include "Aquila/Foundation/Serialization/BinaryReader.h"
#include "Aquila/Foundation/Serialization/BinaryWriter.h"
#include "Aquila/Foundation/Text/StringUtils.h"
#include "Aquila/Platform/Filesystem/VirtualFileSystem.h"

namespace Aquila::Assets {

namespace {

using Foundation::BinaryReader;
using Foundation::BinaryWriter;
using Platform::Filesystem::VirtualFile;
using Platform::Filesystem::VirtualFileSystem;

constexpr Uint32 K_MAGIC = 0x4D495141;
constexpr Uint32 K_SUMMARY_VERSION = 1;
constexpr std::string_view K_EXTENSION = ".aqcache";
constexpr Uint32 K_FORMAT_VERSION = 1;
constexpr Usize K_PREAMBLE_SIZE = 3 * sizeof(Uint32);

struct Header {
	std::string type;
	Uint32 version = 0;
	std::vector<FileStamp> sources;
};

std::vector<Uint8> write_header(const AssetKey &key, Uint32 version, const std::vector<FileStamp> &sources) {
	BinaryWriter header;
	header.string(key.type);
	header.u32(version);
	header.u32(static_cast<Uint32>(sources.size()));
	for (const FileStamp &source : sources) {
		header.string(source.path);
		header.u64(static_cast<Uint64>(source.size));
		header.u64(source.write_time);
	}

	BinaryWriter preamble;
	preamble.u32(K_MAGIC);
	preamble.u32(K_FORMAT_VERSION);
	preamble.u32(static_cast<Uint32>(header.data().size()));
	std::vector<Uint8> out = preamble.take();
	out.insert(out.end(), header.data().begin(), header.data().end());
	return out;
}

Option<Header> read_header(VirtualFile &file) {
	std::array<Uint8, K_PREAMBLE_SIZE> preamble{};
	if (file.read(preamble.data(), preamble.size()) != preamble.size()) {
		return std::nullopt;
	}
	BinaryReader preamble_reader(preamble);
	Uint32 magic = 0;
	Uint32 format = 0;
	Uint32 header_size = 0;
	if (!preamble_reader.u32(magic) || !preamble_reader.u32(format) || !preamble_reader.u32(header_size) ||
		magic != K_MAGIC || format != K_FORMAT_VERSION) {
		return std::nullopt;
	}

	std::vector<Uint8> bytes(header_size);
	if (file.read(bytes.data(), bytes.size()) != bytes.size()) {
		return std::nullopt;
	}
	BinaryReader reader(bytes);
	Header header;
	Uint32 count = 0;
	if (!reader.string(header.type) || !reader.u32(header.version) || !reader.u32(count)) {
		return std::nullopt;
	}
	for (Uint32 i = 0; i < count; ++i) {
		FileStamp source;
		Uint64 size = 0;
		if (!reader.string(source.path) || !reader.u64(size) || !reader.u64(source.write_time)) {
			return std::nullopt;
		}
		source.size = static_cast<Int64>(size);
		header.sources.push_back(std::move(source));
	}
	return header;
}

bool is_current(const Header &header, const AssetKey &key, Uint32 version) {
	return header.type == key.type && header.version == version && !header.sources.empty() &&
		std::ranges::all_of(header.sources, is_unchanged);
}

Unique<VirtualFile> open(const std::string &path) {
	Unique<VirtualFile> file = VirtualFileSystem::get()->open_file(path, AccessMode::Read, OpenMode::Binary);
	return file && file->is_valid() ? std::move(file) : nullptr;
}

std::string temporary_path(const std::string &path) {
	return std::format("{}.{}.tmp", path, std::hash<std::thread::id>{}(std::this_thread::get_id()));
}

}

ImportCache::ImportCache(std::string directory)
	: m_directory(std::move(directory)), m_base(std::filesystem::path(m_directory).parent_path().generic_string()) {
	if (m_base == "/") {
		m_base.clear();
	}
}

std::string ImportCache::mirror_path(const std::string &path) const {
	if (!m_base.empty() && path.starts_with(m_base) && path.size() > m_base.size() && path[m_base.size()] == '/') {
		return m_directory + path.substr(m_base.size());
	}
	return m_directory + path;
}

std::string ImportCache::entry_path(const AssetKey &key) const {
	std::string path = mirror_path(key.path) + "." + Foundation::to_file_name(key.type);
	if (!key.variant.empty()) {
		path += "." + Foundation::to_file_name(key.variant);
	}
	return path + std::string(K_EXTENSION);
}

Option<ImportedAsset> ImportCache::read(const AssetKey &key, Uint32 version) const {
	Unique<VirtualFile> file = open(entry_path(key));
	if (!file) {
		return std::nullopt;
	}
	Option<Header> header = read_header(*file);
	if (!header || !is_current(*header, key, version)) {
		return std::nullopt;
	}
	const auto offset = static_cast<Usize>(file->tell());
	std::vector<Uint8> bytes(static_cast<Usize>(file->size()) - offset);
	if (file->read(bytes.data(), bytes.size()) != bytes.size()) {
		return std::nullopt;
	}
	return ImportedAsset{ .bytes = std::move(bytes), .sources = std::move(header->sources), .summary = nullptr };
}

bool ImportCache::is_fresh(const AssetKey &key, Uint32 version) const {
	Unique<VirtualFile> file = open(entry_path(key));
	const Option<Header> header = file ? read_header(*file) : std::nullopt;
	return header && is_current(*header, key, version);
}

Option<nlohmann::ordered_json> ImportCache::read_summary(const AssetKey &key, Uint32 version) const {
	if (!is_fresh(key, version)) {
		return std::nullopt;
	}
	const std::string text = VirtualFileSystem::get()->read_text_file(summary_path(key.path));
	if (text.empty()) {
		return std::nullopt;
	}
	nlohmann::ordered_json file = nlohmann::ordered_json::parse(text, nullptr, false);
	if (!file.is_object() || file.value("type", std::string()) != key.type || !file.contains("summary")) {
		return std::nullopt;
	}
	return std::move(file["summary"]);
}

bool ImportCache::write_summary(const AssetKey &key, const nlohmann::ordered_json &summary) const {
	if (summary.is_null() || m_base.empty() || !key.path.starts_with(m_base + "/")) {
		return false;
	}
	const nlohmann::ordered_json file = { { "version", K_SUMMARY_VERSION },
										  { "type", key.type },
										  { "summary", summary } };
	const std::string text = file.dump(4) + "\n";
	auto *vfs = VirtualFileSystem::get();
	const std::string path = summary_path(key.path);
	if (vfs->read_text_file(path) == text) {
		return true;
	}
	const std::string temporary = temporary_path(path);
	if (!vfs->write_text_file(temporary, text) || !vfs->rename_file(temporary, path)) {
		vfs->delete_file_aq(temporary);
		AQUILA_LOG_WARNING("ImportCache: can't write {}", path);
		return false;
	}
	return true;
}

bool ImportCache::write(const AssetKey &key, Uint32 version, const ImportedAsset &asset) const {
	auto *vfs = VirtualFileSystem::get();
	const std::string path = entry_path(key);
	if (!vfs->exists(m_directory + "/.gitignore")) {
		vfs->create_directories(m_directory);
		vfs->write_text_file(m_directory + "/.gitignore", "*\n");
	}
	vfs->create_directories(std::filesystem::path(path).parent_path().generic_string());

	write_summary(key, asset.summary);

	std::vector<Uint8> bytes = write_header(key, version, asset.sources);
	bytes.insert(bytes.end(), asset.bytes.begin(), asset.bytes.end());
	const std::string temporary = temporary_path(path);
	if (!vfs->write_file(temporary, bytes) || !vfs->rename_file(temporary, path)) {
		vfs->delete_file_aq(temporary);
		AQUILA_LOG_WARNING("ImportCache: can't write {}", path);
		return false;
	}
	return true;
}

void ImportCache::remove(const std::string &path) const {
	auto *vfs = VirtualFileSystem::get();
	const std::filesystem::path entry(mirror_path(path));
	const std::string folder = entry.parent_path().generic_string();
	const std::string prefix = entry.filename().string() + ".";
	for (const std::string &name : vfs->list_directory(folder)) {
		if (!name.starts_with(prefix) || !name.ends_with(K_EXTENSION) ||
			name.size() < prefix.size() + K_EXTENSION.size()) {
			continue;
		}
		const std::string_view middle =
			std::string_view(name).substr(prefix.size(), name.size() - prefix.size() - K_EXTENSION.size());
		if (std::ranges::count(middle, '.') <= 1) {
			vfs->delete_file_aq(folder + "/" + name);
		}
	}
}

}
