#include "Resources/Assimp/VfsStream.h"

namespace Aquila::Graphics::Resources {

VfsStream::VfsStream(Unique<Platform::Filesystem::VirtualFile> file) : m_file(std::move(file)) {}

size_t VfsStream::Read(void *buffer, size_t size, size_t count) {
	return size == 0 ? 0 : m_file->read(buffer, size * count) / size;
}

size_t VfsStream::Write(const void *, size_t, size_t) {
	return 0;
}

aiReturn VfsStream::Seek(size_t offset, aiOrigin origin) {
	const int whence = origin == aiOrigin_CUR ? SEEK_CUR : (origin == aiOrigin_END ? SEEK_END : SEEK_SET);
	return m_file->seek(static_cast<Int64>(offset), whence) ? aiReturn_SUCCESS : aiReturn_FAILURE;
}

size_t VfsStream::Tell() const {
	return static_cast<size_t>(m_file->tell());
}

size_t VfsStream::FileSize() const {
	return static_cast<size_t>(m_file->size());
}

void VfsStream::Flush() {}

}
