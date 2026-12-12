#ifndef AQUILA_GRAPHICS_ASSIMP_VFS_STREAM_H
#define AQUILA_GRAPHICS_ASSIMP_VFS_STREAM_H

#include "Aquila/Platform/Filesystem/Files/VirtualFile.h"
#include "assimp/IOStream.hpp"

namespace Aquila::Graphics::Resources {

/// One VFS file opened for assimp, read only.
class VfsStream final : public Assimp::IOStream {
  public:
	explicit VfsStream(Unique<Platform::Filesystem::VirtualFile> file);

	size_t Read(void *buffer, size_t size, size_t count) override;
	size_t Write(const void *buffer, size_t size, size_t count) override;
	aiReturn Seek(size_t offset, aiOrigin origin) override;
	[[nodiscard]] size_t Tell() const override;
	[[nodiscard]] size_t FileSize() const override;
	void Flush() override;

  private:
	Unique<Platform::Filesystem::VirtualFile> m_file;
};

}

#endif
