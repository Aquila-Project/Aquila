#ifndef AQUILA_ASSETS_FILE_STAMP_H
#define AQUILA_ASSETS_FILE_STAMP_H

#include "Aquila/Foundation/PrimitiveTypes.h"

namespace Aquila::Assets {

/// A file's size and last write time (whole seconds), to tell later whether it changed.
struct FileStamp {
	/// VFS path.
	std::string path;
	/// -1 when the file isn't there.
	Int64 size = -1;
	Uint64 write_time = 0;

	bool operator==(const FileStamp &) const = default;
};

/// The stamp `path` has now. Any thread.
[[nodiscard]] FileStamp stamp_file(const std::string &path);
/// False once the file was written, resized, removed or created since the stamp was taken. Any thread.
[[nodiscard]] bool is_unchanged(const FileStamp &stamp);

}

#endif
