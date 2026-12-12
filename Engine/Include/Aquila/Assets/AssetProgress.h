#ifndef AQUILA_ASSETS_ASSET_PROGRESS_H
#define AQUILA_ASSETS_ASSET_PROGRESS_H

#include "Aquila/Assets/AssetKey.h"

namespace Aquila::Assets {

/// How many assets of one type an asset's tree holds and how many of them are done (ready or failed).
struct AssetCount {
	/// The type's AssetType::label.
	std::string label;
	Uint32 done = 0;
	Uint32 total = 0;
};

/// Where an asset and everything it needs stand, from AssetLibrary::get_progress().
struct AssetProgress {
	AssetKey key;
	/// 0..1, weighted by the size of the files each asset is made from. Sub-assets weigh nothing.
	F32 fraction = 0.F;
	/// One per labelled type in the tree, in the order they were first met.
	std::vector<AssetCount> counts;
	/// File name of something in the tree that's still loading, empty when nothing is.
	std::string current;
	/// The asset itself isn't read yet, so what it needs isn't known: no counts.
	bool reading = false;
	/// It's being imported from its source file, not read from the Imported folder.
	bool importing = false;
};

/// AssetLibrary::import_folder() at work.
struct FolderImportProgress {
	/// VFS folder, the last one asked for.
	std::string directory;
	Uint32 done = 0;
	Uint32 total = 0;
	/// File name of the file being looked at now.
	std::string current;
};

}

#endif
