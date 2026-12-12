#include "Aquila/Assets/AssetLibrary.h"

#include "Aquila/Foundation/FrameScheduler.h"
#include "Aquila/Foundation/Macros.h"
#include "Aquila/Foundation/Text/StringUtils.h"
#include "Aquila/Foundation/Timer.h"
#include "Aquila/Platform/Filesystem/VirtualFileSystem.h"

namespace Aquila::Assets {

struct LoadedAsset {
	AssetKey key;
	Uint64 load_id = 0;
	Ref<void> value;
	std::vector<FileStamp> sources;
};

/// What the library shares with its jobs. Jobs keep it alive, so they can finish after clear() or the library.
struct AssetJobs {
	std::mutex mutex;
	std::deque<LoadedAsset> loaded;
	std::atomic<Uint32> importing = 0;
	std::atomic<Uint32> queued = 0;
	/// Keys whose source file is being imported right now. Under `mutex`.
	std::set<AssetKey> importing_keys;
	/// import_folder(): files matched and files looked at since the last reset.
	std::atomic<Uint32> folder_total = 0;
	std::atomic<Uint32> folder_done = 0;
	/// Under `mutex`.
	std::string folder_directory;
	std::string folder_current;
	/// Bumped by clear() and set_import_directory(): jobs started before don't write the Imported folder.
	std::atomic<Uint64> generation = 0;
};

namespace {

using Foundation::JobPriority;
using Foundation::JobSystem;
using Platform::Filesystem::VirtualFileSystem;

constexpr auto K_FINISH_BUDGET = std::chrono::milliseconds(8);

void reset_folder_progress(AssetJobs &jobs) {
	jobs.folder_total = 0;
	jobs.folder_done = 0;
	std::scoped_lock lock(jobs.mutex);
	jobs.folder_directory.clear();
	jobs.folder_current.clear();
}

void request_frame() {
	if (Foundation::FrameScheduler::is_initialized()) {
		Foundation::FrameScheduler::get()->request_frame();
	}
}

bool handles(const AssetType &type, std::string_view path) {
	return type.import && std::ranges::any_of(type.extensions, [path](const std::string &extension) {
			   return Foundation::ends_with_ignore_case(path, extension);
		   });
}

void restamp(std::vector<FileStamp> &sources) {
	for (FileStamp &source : sources) {
		source = stamp_file(source.path);
	}
}

void collect_files(const std::string &directory, std::vector<std::string> &files) {
	auto *vfs = VirtualFileSystem::get();
	for (const std::string &name : vfs->list_directory(directory)) {
		const std::string path = directory + "/" + name;
		if (vfs->is_directory(path)) {
			collect_files(path, files);
		} else {
			files.push_back(path);
		}
	}
}

Option<ImportedAsset> run_import(const AssetType &type, const AssetKey &key, AssetJobs &jobs) {
	ImportedAsset asset{ .bytes = {}, .sources = { stamp_file(key.path) }, .summary = nullptr };
	std::vector<std::string> dependencies;
	Option<std::vector<Uint8>> bytes;
	++jobs.importing;
	{
		std::scoped_lock lock(jobs.mutex);
		jobs.importing_keys.insert(key);
	}
	try {
		bytes = type.import(key, dependencies);
	} catch (const std::exception &error) {
		AQUILA_LOG_ERROR("AssetLibrary: importing {} threw: {}", key.describe(), error.what());
	}
	{
		std::scoped_lock lock(jobs.mutex);
		jobs.importing_keys.erase(key);
	}
	--jobs.importing;
	if (!bytes) {
		return std::nullopt;
	}
	asset.bytes = std::move(*bytes);
	for (const std::string &dependency : dependencies) {
		asset.sources.push_back(stamp_file(dependency));
	}
	return asset;
}

LoadedAsset load_or_import(const AssetType &type, const AssetKey &key, const Option<ImportCache> &cache,
						   AssetJobs &jobs, Uint64 generation) {
	LoadedAsset loaded{ .key = key, .load_id = 0, .value = nullptr, .sources = {} };
	if (type.generated) {
		loaded.value = type.read(key, {});
		return loaded;
	}

	if (!type.import) {
		loaded.sources = { stamp_file(key.path) };
		const Option<std::vector<Uint8>> bytes = VirtualFileSystem::get()->read_file(key.path);
		if (!bytes) {
			AQUILA_LOG_WARNING("AssetLibrary: can't read {}", key.path);
			return loaded;
		}
		loaded.value = type.read(key, *bytes);
		return loaded;
	}

	if (cache) {
		if (Option<ImportedAsset> cached = cache->read(key, type.version)) {
			loaded.value = type.read(key, cached->bytes);
			if (loaded.value) {
				if (type.summarize && !cache->read_summary(key, type.version)) {
					cache->write_summary(key, type.summarize(key, loaded.value));
				}
				loaded.sources = std::move(cached->sources);
				return loaded;
			}
		}
	}

	Option<ImportedAsset> imported = run_import(type, key, jobs);
	if (!imported) {
		loaded.sources = { stamp_file(key.path) };
		return loaded;
	}
	loaded.value = type.read(key, imported->bytes);
	if (loaded.value && type.summarize) {
		imported->summary = type.summarize(key, loaded.value);
	}
	if (cache && jobs.generation == generation) {
		cache->write(key, type.version, *imported);
	}
	loaded.sources = std::move(imported->sources);
	return loaded;
}

LoadedAsset load_asset(const AssetType &type, const AssetKey &key, const Option<ImportCache> &cache, AssetJobs &jobs,
					   Uint64 generation) {
	try {
		return load_or_import(type, key, cache, jobs, generation);
	} catch (const std::exception &error) {
		AQUILA_LOG_ERROR("AssetLibrary: loading {} threw: {}", key.describe(), error.what());
		return { .key = key, .load_id = 0, .value = nullptr, .sources = { stamp_file(key.path) } };
	}
}

void import_if_stale(const AssetType &type, const AssetKey &key, const ImportCache &cache, AssetJobs &jobs,
					 Uint64 generation) {
	if (jobs.generation != generation) {
		return;
	}
	if (cache.is_fresh(key, type.version)) {
		if (type.summarize && !cache.read_summary(key, type.version)) {
			if (Option<ImportedAsset> cached = cache.read(key, type.version)) {
				if (const Ref<void> value = type.read(key, cached->bytes)) {
					cache.write_summary(key, type.summarize(key, value));
				}
			}
		}
		return;
	}
	Option<ImportedAsset> imported = run_import(type, key, jobs);
	if (!imported || jobs.generation != generation) {
		return;
	}
	if (type.summarize) {
		if (const Ref<void> value = type.read(key, imported->bytes)) {
			imported->summary = type.summarize(key, value);
		}
	}
	cache.write(key, type.version, *imported);
}

void import_files(const std::string &directory, const std::vector<AssetType> &importers, const ImportCache &cache,
				  const Ref<AssetJobs> &jobs, Uint64 generation) {
	std::vector<std::string> files;
	collect_files(directory, files);
	std::vector<std::pair<const AssetType *, std::string>> matched;
	for (const std::string &path : files) {
		const auto type =
			std::ranges::find_if(importers, [&path](const AssetType &type) { return handles(type, path); });
		if (type != importers.end()) {
			matched.emplace_back(&*type, path);
		}
	}
	if (jobs->generation != generation) {
		return;
	}
	{
		std::scoped_lock lock(jobs->mutex);
		jobs->folder_directory = directory;
	}
	jobs->folder_total += static_cast<Uint32>(matched.size());

	for (const auto &[type, path] : matched) {
		const AssetKey key{ .type = type->id, .path = path, .variant = type->default_variant };
		++jobs->queued;
		JobSystem::get()->schedule(JobPriority::Low, "Import " + path, [type = *type, key, cache, jobs, generation] {
			const bool current = jobs->generation == generation;
			if (current) {
				std::scoped_lock lock(jobs->mutex);
				jobs->folder_current = std::filesystem::path(key.path).filename().string();
			}
			import_if_stale(type, key, cache, *jobs, generation);
			if (current && jobs->generation == generation) {
				++jobs->folder_done;
			}
			--jobs->queued;
			request_frame();
		});
	}
}

}

AssetLibrary::AssetLibrary() : m_jobs(std::make_shared<AssetJobs>()) {}

AssetLibrary::~AssetLibrary() {
	++m_jobs->generation;
}

Foundation::Registration AssetLibrary::add_type(AssetType type) {
	const std::string id = type.id;
	if (!m_types.try_emplace(id, std::move(type)).second) {
		AQUILA_LOG_WARNING("AssetLibrary: the asset type '{}' is already registered, keeping the first one", id);
		return {};
	}
	return m_registrations.make([this, id] { m_types.erase(id); });
}

const AssetType *AssetLibrary::find_type(std::string_view id) const {
	const auto it = m_types.find(id);
	return it == m_types.end() ? nullptr : &it->second;
}

const AssetType *AssetLibrary::find_importer(std::string_view path) const {
	for (const auto &[id, type] : m_types) {
		if (handles(type, path)) {
			return &type;
		}
	}
	return nullptr;
}

void AssetLibrary::set_import_directory(std::string directory) {
	++m_jobs->generation;
	reset_folder_progress(*m_jobs);
	m_cache = directory.empty() ? std::nullopt : Option<ImportCache>(ImportCache(std::move(directory)));
}

Ref<AssetEntry> AssetLibrary::load_entry(const AssetKey &key, JobPriority priority) {
	if (key.is_empty()) {
		return nullptr;
	}
	auto [it, added] = m_records.try_emplace(key);
	Record &record = it->second;
	if (!added) {
		return record.entry;
	}
	record.entry = std::make_shared<AssetEntry>(AssetEntry{ .key = key, .state = AssetState::Loading, .value = {} });
	record.priority = priority;
	record.order = ++m_next_order;
	const AssetType *type = type_of(record);
	if (type == nullptr) {
		return record.entry;
	}

	if (!type->parent.empty()) {
		const Ref<AssetEntry> parent = load_entry({ .type = type->parent, .path = key.path, .variant = {} }, priority);
		if (parent->state != AssetState::Loading) {
			apply(record, parent->value ? type->extract(key, parent->value) : nullptr);
		}
		return record.entry;
	}
	start(record, priority);
	return record.entry;
}

Ref<AssetEntry> AssetLibrary::load_entry_now(const AssetKey &key) {
	if (key.is_empty()) {
		return nullptr;
	}
	auto [it, added] = m_records.try_emplace(key);
	Record &record = it->second;
	if (added) {
		record.entry =
			std::make_shared<AssetEntry>(AssetEntry{ .key = key, .state = AssetState::Loading, .value = {} });
		record.order = ++m_next_order;
	}
	if (record.entry->state != AssetState::Loading) {
		return record.entry;
	}
	const AssetType *type = type_of(record);
	if (type == nullptr) {
		return record.entry;
	}

	if (!type->parent.empty()) {
		const Ref<AssetEntry> parent = load_entry_now({ .type = type->parent, .path = key.path, .variant = {} });
		apply(record, parent->value ? type->extract(key, parent->value) : nullptr);
		return record.entry;
	}
	record.loading = false;
	LoadedAsset loaded = load_asset(*type, key, m_cache, *m_jobs, m_jobs->generation);
	loaded.load_id = ++record.load_id;
	finish(std::move(loaded));
	return record.entry;
}

const AssetType *AssetLibrary::type_of(Record &record) {
	const AssetType *type = find_type(record.entry->key.type);
	if (type == nullptr) {
		AQUILA_LOG_ERROR("AssetLibrary: no asset type '{}' to load {}", record.entry->key.type, record.entry->key.path);
		record.entry->state = AssetState::Failed;
	}
	return type;
}

void AssetLibrary::start(Record &record, JobPriority priority) {
	const AssetType *type = find_type(record.entry->key.type);
	if (type == nullptr || !type->parent.empty()) {
		return;
	}
	record.loading = true;
	const Uint64 load_id = ++record.load_id;
	const AssetKey key = record.entry->key;
	if (!type->generated) {
		record.size = std::max<Int64>(stamp_file(key.path).size, 0);
	}
	JobSystem::get()->schedule(
		priority, "Load " + key.describe(),
		[type = *type, key, load_id, cache = m_cache, jobs = m_jobs, generation = m_jobs->generation.load()] {
			LoadedAsset loaded = load_asset(type, key, cache, *jobs, generation);
			loaded.load_id = load_id;
			{
				std::scoped_lock lock(jobs->mutex);
				jobs->loaded.push_back(std::move(loaded));
			}
			request_frame();
		});
}

void AssetLibrary::finish(LoadedAsset loaded) {
	const auto it = m_records.find(loaded.key);
	if (it == m_records.end() || it->second.load_id != loaded.load_id) {
		return;
	}
	Record &record = it->second;
	record.loading = false;
	record.sources = std::move(loaded.sources);

	Ref<void> value = std::move(loaded.value);
	const AssetType *type = find_type(loaded.key.type);
	if (value && type != nullptr && type->finish) {
		value = type->finish(loaded.key, value);
	}
	apply(record, std::move(value));
}

void AssetLibrary::apply(Record &record, Ref<void> value) {
	AssetEntry &entry = *record.entry;
	const bool had_value = entry.value != nullptr;
	const bool changed = value != nullptr;
	if (changed) {
		entry.value = std::move(value);
		entry.state = AssetState::Ready;
	} else if (!had_value) {
		entry.state = AssetState::Failed;
	}
	++m_revision;

	if (changed || !had_value) {
		extract_children(entry.key, entry.value);
	}
	if (changed) {
		const AssetType *type = find_type(entry.key.type);
		record.needs = type != nullptr && type->needs ? type->needs(entry.key, entry.value) : std::vector<AssetKey>{};
		for (const AssetKey &need : record.needs) {
			load_entry(need, record.priority);
		}
	}
	if (changed && had_value) {
		on_changed(entry.key);
	} else if (changed) {
		on_ready(entry.key);
	}
}

void AssetLibrary::extract_children(const AssetKey &parent, const Ref<void> &value) {
	const bool has_children =
		std::ranges::any_of(m_types, [&parent](const auto &entry) { return entry.second.parent == parent.type; });
	if (!has_children) {
		return;
	}
	for (auto &[key, record] : m_records) {
		const AssetType *type = find_type(key.type);
		if (type != nullptr && type->parent == parent.type && key.path == parent.path) {
			apply(record, value ? type->extract(key, value) : nullptr);
		}
	}
}

bool AssetLibrary::drain(bool budgeted) {
	std::deque<LoadedAsset> loaded;
	{
		std::scoped_lock lock(m_jobs->mutex);
		loaded.swap(m_jobs->loaded);
	}

	const Uint64 revision = m_revision;
	const Foundation::TimePoint deadline = Foundation::now() + K_FINISH_BUDGET;
	while (!loaded.empty()) {
		finish(std::move(loaded.front()));
		loaded.pop_front();
		if (budgeted && Foundation::now() >= deadline) {
			break;
		}
	}

	if (!loaded.empty()) {
		{
			std::scoped_lock lock(m_jobs->mutex);
			m_jobs->loaded.insert(m_jobs->loaded.begin(), std::make_move_iterator(loaded.begin()),
								  std::make_move_iterator(loaded.end()));
		}
		request_frame();
	}
	return m_revision != revision;
}

bool AssetLibrary::update() {
	return drain(true);
}

void AssetLibrary::finish_loading() {
	const auto loading = [this] {
		return std::ranges::any_of(m_records, [](const auto &entry) { return entry.second.loading; });
	};
	while (loading()) {
		JobSystem::get()->wait_for_all();
		bool has_results = false;
		{
			std::scoped_lock lock(m_jobs->mutex);
			has_results = !m_jobs->loaded.empty();
		}
		if (!has_results) {
			break;
		}
		drain(false);
	}
}

void AssetLibrary::poll_changes() {
	for (auto &[key, record] : m_records) {
		if (!record.loading && !record.sources.empty() && !std::ranges::all_of(record.sources, is_unchanged)) {
			start(record, JobPriority::High);
		}
	}
}

void AssetLibrary::import_folder(const std::string &directory) {
	if (!m_cache) {
		return;
	}
	std::vector<AssetType> importers;
	for (const auto &[id, type] : m_types) {
		if (type.import && !type.extensions.empty()) {
			importers.push_back(type);
		}
	}

	JobSystem::get()->schedule(
		JobPriority::Low, "Import " + directory,
		[directory, importers = std::move(importers), cache = *m_cache, jobs = m_jobs,
		 generation = m_jobs->generation.load()] { import_files(directory, importers, cache, jobs, generation); });
}

void AssetLibrary::reimport(const std::string &path) {
	if (m_cache) {
		m_cache->remove(path);
	}
	for (auto &[key, record] : m_records) {
		if (key.path == path) {
			start(record, JobPriority::High);
		}
	}
}

void AssetLibrary::saved(const AssetKey &key) {
	if (const auto it = m_records.find(key); it != m_records.end()) {
		restamp(it->second.sources);
	}
	on_changed(key);
}

void AssetLibrary::replace(const AssetKey &key, Ref<void> value) {
	auto [it, added] = m_records.try_emplace(key);
	Record &record = it->second;
	if (added) {
		record.entry =
			std::make_shared<AssetEntry>(AssetEntry{ .key = key, .state = AssetState::Loading, .value = {} });
		record.sources = { stamp_file(key.path) };
	}
	++record.load_id;
	record.loading = false;
	restamp(record.sources);
	apply(record, std::move(value));
}

void AssetLibrary::clear() {
	m_records.clear();
	m_complete.clear();
	++m_jobs->generation;
	reset_folder_progress(*m_jobs);
	std::scoped_lock lock(m_jobs->mutex);
	m_jobs->loaded.clear();
}

Usize AssetLibrary::get_pending_count() const {
	const auto loading = std::ranges::count_if(m_records, [](const auto &entry) { return entry.second.loading; });
	return static_cast<Usize>(loading) + m_jobs->queued;
}

Usize AssetLibrary::get_importing_count() const {
	return m_jobs->importing + m_jobs->queued;
}

bool AssetLibrary::is_complete(const AssetKey &key) const {
	if (m_complete_revision != m_revision) {
		m_complete.clear();
		m_complete_revision = m_revision;
	}
	std::set<AssetKey> visiting;
	return is_complete(key, visiting);
}

bool AssetLibrary::is_complete(const AssetKey &key, std::set<AssetKey> &visiting) const {
	if (const auto known = m_complete.find(key); known != m_complete.end()) {
		return known->second;
	}
	const auto it = m_records.find(key);
	if (it == m_records.end()) {
		return false;
	}
	if (!visiting.insert(key).second) {
		return true;
	}
	const Record &record = it->second;
	bool complete = record.entry->state != AssetState::Loading;
	if (record.entry->state == AssetState::Ready) {
		complete = std::ranges::all_of(record.needs,
									   [this, &visiting](const AssetKey &need) { return is_complete(need, visiting); });
	}
	m_complete[key] = complete;
	return complete;
}

Int64 AssetLibrary::weight_of(const Record &record) const {
	const AssetType *type = find_type(record.entry->key.type);
	if (type == nullptr || type->generated || !type->parent.empty()) {
		return 0;
	}
	Int64 weight = 0;
	for (const FileStamp &source : record.sources) {
		weight += std::max<Int64>(source.size, 0);
	}
	return std::max<Int64>(weight > 0 ? weight : record.size, 1);
}

void AssetLibrary::add_progress(const AssetKey &key, AssetProgress &progress, Int64 &done, Int64 &total,
								std::set<AssetKey> &seen) const {
	const auto it = m_records.find(key);
	if (it == m_records.end() || !seen.insert(key).second) {
		return;
	}
	const Record &record = it->second;
	const bool finished = record.entry->state != AssetState::Loading;
	const Int64 weight = weight_of(record);
	total += weight;
	if (finished) {
		done += weight;
	}

	const AssetType *type = find_type(key.type);
	if (key != progress.key && type != nullptr && !type->label.empty()) {
		auto count = std::ranges::find(progress.counts, type->label, &AssetCount::label);
		if (count == progress.counts.end()) {
			progress.counts.push_back({ .label = type->label, .done = 0, .total = 0 });
			count = progress.counts.end() - 1;
		}
		++count->total;
		if (finished) {
			++count->done;
		}
	}

	for (const AssetKey &need : record.needs) {
		add_progress(need, progress, done, total, seen);
	}
	if (!finished && progress.current.empty()) {
		progress.current = std::filesystem::path(key.path).filename().string();
	}
}

AssetProgress AssetLibrary::get_progress(const AssetKey &key) const {
	AssetProgress progress{ .key = key,
							.fraction = 0.F,
							.counts = {},
							.current = {},
							.reading = true,
							.importing = false };
	const auto it = m_records.find(key);
	if (it == m_records.end()) {
		return progress;
	}
	progress.reading = it->second.entry->state == AssetState::Loading;
	{
		std::scoped_lock lock(m_jobs->mutex);
		progress.importing = m_jobs->importing_keys.contains(key);
	}
	Int64 done = 0;
	Int64 total = 0;
	std::set<AssetKey> seen;
	add_progress(key, progress, done, total, seen);
	progress.fraction = total > 0 ? static_cast<F32>(static_cast<F64>(done) / static_cast<F64>(total)) : 1.F;
	return progress;
}

std::vector<AssetProgress> AssetLibrary::get_loading() const {
	std::set<AssetKey> needed;
	std::vector<std::pair<Uint64, const AssetKey *>> candidates;
	for (const auto &[key, record] : m_records) {
		if (is_complete(key)) {
			continue;
		}
		needed.insert(record.needs.begin(), record.needs.end());
		const AssetType *type = find_type(key.type);
		if (type == nullptr || type->label.empty()) {
			continue;
		}
		if (!type->parent.empty() && !is_complete({ .type = type->parent, .path = key.path, .variant = {} })) {
			continue;
		}
		candidates.emplace_back(record.order, &key);
	}
	std::ranges::sort(candidates, {}, &std::pair<Uint64, const AssetKey *>::first);

	std::vector<AssetProgress> loading;
	for (const auto &[order, key] : candidates) {
		if (!needed.contains(*key)) {
			loading.push_back(get_progress(*key));
		}
	}
	return loading;
}

Option<nlohmann::ordered_json> AssetLibrary::read_summary(const AssetKey &key) const {
	const AssetType *type = find_type(key.type);
	if (!m_cache || type == nullptr || !type->summarize) {
		return std::nullopt;
	}
	return m_cache->read_summary(key, type->version);
}

Option<FolderImportProgress> AssetLibrary::get_folder_import() const {
	const Uint32 total = m_jobs->folder_total;
	const Uint32 done = m_jobs->folder_done;
	if (done >= total) {
		return std::nullopt;
	}
	FolderImportProgress progress{ .directory = {}, .done = done, .total = total, .current = {} };
	std::scoped_lock lock(m_jobs->mutex);
	progress.directory = m_jobs->folder_directory;
	progress.current = m_jobs->folder_current;
	return progress;
}

}
