#ifndef AQUILA_TESTS_TEST_ASSET_LIBRARY_H
#define AQUILA_TESTS_TEST_ASSET_LIBRARY_H

#include "Aquila/Assets/AssetLibrary.h"
#include "Aquila/Foundation/JobSystem.h"
#include "Aquila/Graphics/Assets/GraphicsAssets.h"
#include "Aquila/Platform/Filesystem/VirtualFileSystem.h"

namespace Aquila::Tests {

/// The AssetLibrary with the Graphics mesh and model types (no GPU types), started the first time (with the JobSystem
/// and the VFS when they aren't running) and kept for the whole test run, like the VFS mounts the tests share. Forgets what earlier tests loaded and caches nothing
/// until a test sets an import directory.
inline Assets::AssetLibrary &test_asset_library() {
	static const std::vector<Foundation::Registration> types = [] {
		if (!Foundation::JobSystem::is_initialized()) {
			Foundation::JobSystem::init(2);
		}
		if (!Platform::Filesystem::VirtualFileSystem::is_initialized()) {
			Platform::Filesystem::VirtualFileSystem::init();
		}
		Assets::AssetLibrary::init();
		return Graphics::add_graphics_asset_types(*Assets::AssetLibrary::get(), nullptr);
	}();
	Assets::AssetLibrary::get()->clear();
	Assets::AssetLibrary::get()->set_import_directory({});
	return *Assets::AssetLibrary::get();
}

}

#endif
