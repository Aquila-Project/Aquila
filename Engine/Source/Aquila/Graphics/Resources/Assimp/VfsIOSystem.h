#ifndef AQUILA_GRAPHICS_ASSIMP_VFS_IO_SYSTEM_H
#define AQUILA_GRAPHICS_ASSIMP_VFS_IO_SYSTEM_H

#include "assimp/IOSystem.hpp"

namespace Aquila::Graphics::Resources {

/// Lets assimp open files through the VFS, so a model finds the files it references (a glTF's .bin, textures) next
/// to it. Give it to Assimp::Importer::SetIOHandler, which takes ownership.
class VfsIOSystem final : public Assimp::IOSystem {
  public:
	/// `opened`, when set, gets the path of every file assimp opens (once each).
	explicit VfsIOSystem(std::vector<std::string> *opened = nullptr) : m_opened(opened) {}

	bool Exists(const char *path) const override;
	[[nodiscard]] char getOsSeparator() const override;
	Assimp::IOStream *Open(const char *path, const char *mode) override;
	void Close(Assimp::IOStream *stream) override;

  private:
	std::vector<std::string> *m_opened = nullptr;
};

}

#endif
