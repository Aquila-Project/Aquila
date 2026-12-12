#ifndef AQUILA_ASSETS_ASSET_LIBRARY_H
#define AQUILA_ASSETS_ASSET_LIBRARY_H

#include "Aquila/Assets/AssetProgress.h"
#include "Aquila/Assets/AssetRef.h"
#include "Aquila/Assets/AssetType.h"
#include "Aquila/Assets/FileStamp.h"
#include "Aquila/Assets/ImportCache.h"
#include "Aquila/Foundation/JobSystem.h"
#include "Aquila/Foundation/Registration.h"
#include "Aquila/Foundation/Signal.h"
#include "Aquila/Foundation/Singleton.h"

namespace Aquila::Assets {

struct AssetJobs;
struct LoadedAsset;

/// Turns keys into shared assets: one copy of each asset, loaded on the JobSystem, imported files cached in the
/// Imported folder, reloaded when the files they were made from change. Every kind of asset goes through it, each
/// registered as an AssetType.
///
/// Main thread only, apart from what runs inside the jobs. Assets stay loaded until clear().
///
/// @code
/// AssetRef<Model> rock = AssetLibrary::get()->load<Model>(model_key("/project/Content/rock.glb"));
/// if (Ref<Model> model = rock.get()) {
/// 	...
/// }
/// @endcode
class AssetLibrary : public Foundation::Singleton<AssetLibrary> {
  public:
	AssetLibrary();
	~AssetLibrary();

	AQUILA_NONCOPYABLE(AssetLibrary);
	AQUILA_NONMOVEABLE(AssetLibrary);

	/// One type per id, a second one is refused (logged) and gets an inactive registration.
	[[nodiscard]] Foundation::Registration add_type(AssetType type);
	[[nodiscard]] const AssetType *find_type(std::string_view id) const;
	/// The type that imports files with `path`'s extension, null when none does.
	[[nodiscard]] const AssetType *find_importer(std::string_view path) const;

	/// Right away: the handle, empty until the asset is ready. Starts loading it the first time.
	template <typename T>
	[[nodiscard]] AssetRef<T> load(const AssetKey &key,
								   Foundation::JobPriority priority = Foundation::JobPriority::High) {
		return AssetRef<T>(load_entry(key, priority));
	}
	/// load(), but when the asset isn't ready yet it's loaded here, blocking. For tools that need it at once (placing a
	/// model, the material inspector). Quick once the asset is in the Imported folder.
	template <typename T> [[nodiscard]] AssetRef<T> load_now(const AssetKey &key) {
		return AssetRef<T>(load_entry_now(key));
	}

	/// Where imports are cached, a VFS folder ("/project/Imported"). Empty: nothing is cached (games, tests).
	void set_import_directory(std::string directory);
	/// Imports into the Imported folder, in the background, every file under `directory` (a VFS folder, recursive) a
	/// type imports, as that type's default variant. Nothing is loaded into memory: it's so later loads are quick.
	void import_folder(const std::string &directory);
	/// Forgets what the Imported folder holds for `path` and loads again every asset made from it.
	void reimport(const std::string &path);

	/// The editor wrote the asset's file itself (it saved an edited material): takes the files' new stamps so
	/// poll_changes() doesn't reload it, and fires on_changed.
	void saved(const AssetKey &key);
	/// The editor made a new version of the asset itself: hands it to every handle, then works like saved().
	void replace(const AssetKey &key, Ref<void> value);

	/// Finishes what the jobs loaded (GPU uploads, materials), a few milliseconds' worth per call, and asks for another
	/// frame when more is waiting. Application calls it at the start of every frame.
	/// @return true when an asset became ready or changed
	bool update();
	/// Blocks until every asset that's loading is ready or failed. For games, which would rather start a moment later
	/// than show assets popping in, and for tests.
	void finish_loading();
	/// Hot reload: loads again, in the background, every asset whose files changed on disk, and retries failed ones
	/// whose files changed. Application calls it every 0.5 s while hot reload is on.
	void poll_changes();
	/// Forgets every asset, for when the project changes. Handles keep what they hold, loads still running are
	/// thrown away.
	void clear();

	/// Assets that are loading plus files import_folder() still has to look at.
	[[nodiscard]] Usize get_pending_count() const;
	/// Files being imported right now or waiting for import_folder(), for "Importing N assets".
	[[nodiscard]] Usize get_importing_count() const;
	/// The asset and everything it needs (AssetType::needs, all the way down) are ready or failed. A failed asset
	/// counts as done, so one missing texture doesn't hold a model back. During a reload the old values count. False
	/// for a key nobody asked for. Cheap: remembered until the revision moves.
	[[nodiscard]] bool is_complete(const AssetKey &key) const;
	/// Where `key` and its tree stand. A key nobody asked for reads as `reading`.
	[[nodiscard]] AssetProgress get_progress(const AssetKey &key) const;
	/// One entry per load that isn't complete yet and isn't needed by another one: what a "Loading..." list shows.
	/// Only types with a label are listed. Oldest first.
	[[nodiscard]] std::vector<AssetProgress> get_loading() const;
	/// import_folder() while it has files left to look at, nullopt otherwise.
	[[nodiscard]] Option<FolderImportProgress> get_folder_import() const;
	/// What AssetType::summarize said about `key`, read from the .aqimport next to its file: the asset isn't loaded or
	/// imported. Nullopt when there's no Imported folder, the cached import is out of date (or not there yet) or the
	/// type has no summary. Main thread.
	[[nodiscard]] Option<nlohmann::ordered_json> read_summary(const AssetKey &key) const;

	/// Bumped whenever an asset becomes ready, changes or fails. Cheap to compare every frame.
	[[nodiscard]] Uint64 get_revision() const { return m_revision; }

	/// The first time an asset is ready.
	Signal<void(const AssetKey &)> on_ready;
	/// After a reload, replace() or saved().
	Signal<void(const AssetKey &)> on_changed;

  private:
	struct Record {
		Ref<AssetEntry> entry;
		/// Bumped when a load starts, results of older loads are dropped.
		Uint64 load_id = 0;
		bool loading = false;
		/// What it was made from, compared by poll_changes().
		std::vector<FileStamp> sources;
		/// What its type's `needs` returned for its current value.
		std::vector<AssetKey> needs;
		Foundation::JobPriority priority = Foundation::JobPriority::High;
		/// When it was first asked for, for get_loading()'s order.
		Uint64 order = 0;
		/// Size of the key's own file when the load started, the progress weight until `sources` is known.
		Int64 size = 0;
	};

	Ref<AssetEntry> load_entry(const AssetKey &key, Foundation::JobPriority priority);
	Ref<AssetEntry> load_entry_now(const AssetKey &key);
	/// Null and the record failed when the key's type isn't registered.
	const AssetType *type_of(Record &record);
	void start(Record &record, Foundation::JobPriority priority);
	void finish(LoadedAsset loaded);
	/// Gives the record its new asset (null = failed), extracts its sub-assets and fires the signals.
	void apply(Record &record, Ref<void> value);
	void extract_children(const AssetKey &parent, const Ref<void> &value);
	bool drain(bool budgeted);
	bool is_complete(const AssetKey &key, std::set<AssetKey> &visiting) const;
	void add_progress(const AssetKey &key, AssetProgress &progress, Int64 &done, Int64 &total,
					  std::set<AssetKey> &seen) const;
	[[nodiscard]] Int64 weight_of(const Record &record) const;

	std::map<std::string, AssetType, std::less<>> m_types;
	std::map<AssetKey, Record> m_records;
	Option<ImportCache> m_cache;
	Ref<AssetJobs> m_jobs;
	Uint64 m_revision = 0;
	Uint64 m_next_order = 0;
	mutable std::map<AssetKey, bool> m_complete;
	mutable Uint64 m_complete_revision = 0;
	Foundation::RegistrationOwner m_registrations;
};

}

#endif
