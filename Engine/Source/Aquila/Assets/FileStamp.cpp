#include "Aquila/Assets/FileStamp.h"

#include "Aquila/Platform/Filesystem/VirtualFileSystem.h"

namespace Aquila::Assets {

FileStamp stamp_file(const std::string &path) {
	auto *vfs = Platform::Filesystem::VirtualFileSystem::get();
	const Int64 size = vfs->get_file_size(path);
	return { .path = path, .size = size, .write_time = size < 0 ? 0 : vfs->get_last_write_time(path) };
}

bool is_unchanged(const FileStamp &stamp) {
	return stamp_file(stamp.path) == stamp;
}

}
