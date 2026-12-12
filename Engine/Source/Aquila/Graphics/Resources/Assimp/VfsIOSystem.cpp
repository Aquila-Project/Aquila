#include "Resources/Assimp/VfsIOSystem.h"

#include "Aquila/Platform/Filesystem/VirtualFileSystem.h"
#include "Resources/Assimp/VfsStream.h"

namespace Aquila::Graphics::Resources {

using Platform::Filesystem::VirtualFile;
using Platform::Filesystem::VirtualFileSystem;

bool VfsIOSystem::Exists(const char *path) const {
	return VirtualFileSystem::get()->exists(path);
}

char VfsIOSystem::getOsSeparator() const {
	return '/';
}

Assimp::IOStream *VfsIOSystem::Open(const char *path, const char *) {
	Unique<VirtualFile> file = VirtualFileSystem::get()->open_file(path, AccessMode::Read, OpenMode::Binary);
	if (!file || !file->is_valid()) {
		return nullptr;
	}
	if (m_opened != nullptr && std::ranges::find(*m_opened, path) == m_opened->end()) {
		m_opened->emplace_back(path);
	}
	return new VfsStream(std::move(file));
}

void VfsIOSystem::Close(Assimp::IOStream *stream) {
	delete stream;
}

}
