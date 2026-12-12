#include <doctest.h>

#include "Aquila/Assets/AssetLibrary.h"
#include "Aquila/Foundation/JobSystem.h"
#include "Aquila/Platform/Filesystem/NativeFileSystem.h"
#include "Aquila/Platform/Filesystem/VirtualFileSystem.h"

using namespace Aquila;
using namespace Aquila::Assets;
using Platform::Filesystem::VirtualFileSystem;

namespace {

constexpr std::string_view K_ROOT = "/asset-tests";

std::string text_of(std::span<const Uint8> bytes) {
	return { reinterpret_cast<const char *>(bytes.data()), bytes.size() };
}

std::vector<Uint8> bytes_of(std::string_view text) {
	return { text.begin(), text.end() };
}

std::string path(std::string_view name) {
	return std::string(K_ROOT) + "/" + std::string(name);
}

void write(std::string_view name, std::string_view text) {
	VirtualFileSystem::get()->write_text_file(path(name), std::string(text));
}

AssetKey text_key(std::string_view name) {
	return { .type = "text", .path = path(name), .variant = {} };
}

/// A test asset kind: importing upper-cases the file (and appends the file named in the variant, as a
/// dependency), reading wraps the bytes in a string, finishing adds "!".
struct Fixture {
	std::filesystem::path directory;
	Ref<std::atomic<int>> imports = std::make_shared<std::atomic<int>>(0);
	std::vector<Foundation::Registration> types;

	Fixture() {
		directory = std::filesystem::temp_directory_path() /
			std::format("aquila-asset-tests-{}", std::chrono::steady_clock::now().time_since_epoch().count());
		std::filesystem::create_directories(directory);
		Foundation::JobSystem::init(2);
		VirtualFileSystem::init();
		VirtualFileSystem::get()->mount(std::string(K_ROOT),
										std::make_shared<Platform::Filesystem::NativeFileSystem>(directory.string()));
		AssetLibrary::init();
		types.push_back(AssetLibrary::get()->add_type(text_type(1)));
	}

	~Fixture() {
		Foundation::JobSystem::shutdown();
		types.clear();
		AssetLibrary::shutdown();
		VirtualFileSystem::shutdown();
		std::error_code error;
		std::filesystem::remove_all(directory, error);
	}

	AQUILA_NONCOPYABLE(Fixture);
	AQUILA_NONMOVEABLE(Fixture);

	[[nodiscard]] AssetType text_type(Uint32 version) const {
		return {
			.id = "text",
			.version = version,
			.extensions = { ".txt" },
			.default_variant = {},
			.label = {},
			.import =
				[imports = imports](const AssetKey &key, std::vector<std::string> &dependencies) {
					++*imports;
					Option<std::vector<Uint8>> bytes = VirtualFileSystem::get()->read_file(key.path);
					if (!bytes) {
						return Option<std::vector<Uint8>>();
					}
					std::string text = text_of(*bytes);
					std::ranges::transform(text, text.begin(), [](char c) { return std::toupper(c); });
					if (!key.variant.empty()) {
						dependencies.push_back(path(key.variant));
						text += VirtualFileSystem::get()->read_text_file(path(key.variant));
					}
					return Option<std::vector<Uint8>>(bytes_of(text));
				},
			.read = [](const AssetKey &, std::span<const Uint8> bytes) -> Ref<void> {
				return std::make_shared<std::string>(text_of(bytes));
			},
			.finish = [](const AssetKey &, const Ref<void> &value) -> Ref<void> {
				return std::make_shared<std::string>(*std::static_pointer_cast<std::string>(value) + "!");
			},
			.summarize = {},
			.generated = false,
			.parent = {},
			.extract = {},
			.needs = {},
		};
	}

	static void use_imported_folder() { AssetLibrary::get()->set_import_directory(path("Imported")); }

	static std::string load(std::string_view name) {
		AssetRef<std::string> text = AssetLibrary::get()->load<std::string>(text_key(name));
		AssetLibrary::get()->finish_loading();
		return text.get() ? *text.get() : std::string("<none>");
	}
};

}

TEST_SUITE("AssetLibrary") {
	TEST_CASE("an asset loads in the background and is ready after update") {
		Fixture fixture;
		write("hello.txt", "hello");
		int ready = 0;
		AssetLibrary::get()->on_ready.connect([&ready](const AssetKey &) { ++ready; });

		AssetRef<std::string> text = AssetLibrary::get()->load<std::string>(text_key("hello.txt"));
		CHECK(text.get_key() == text_key("hello.txt"));
		AssetLibrary::get()->finish_loading();

		REQUIRE(text.is_ready());
		CHECK(*text.get() == "HELLO!");
		CHECK(ready == 1);
		CHECK(AssetLibrary::get()->load<std::string>(text_key("hello.txt")) == text);
	}

	TEST_CASE("load_now makes the asset there and then") {
		Fixture fixture;
		write("now.txt", "now");
		AssetRef<std::string> text = AssetLibrary::get()->load_now<std::string>(text_key("now.txt"));
		REQUIRE(text.is_ready());
		CHECK(*text.get() == "NOW!");
	}

	TEST_CASE("a missing file fails, an unknown type fails") {
		Fixture fixture;
		AssetRef<std::string> missing = AssetLibrary::get()->load_now<std::string>(text_key("missing.txt"));
		CHECK(missing.has_failed());
		CHECK(missing.get() == nullptr);

		AssetRef<std::string> unknown =
			AssetLibrary::get()->load<std::string>({ .type = "nope", .path = path("a.txt"), .variant = {} });
		CHECK(unknown.has_failed());
	}

	TEST_CASE("the Imported folder keeps an import until its source changes") {
		Fixture fixture;
		Fixture::use_imported_folder();
		write("cached.txt", "one");

		CHECK(Fixture::load("cached.txt") == "ONE!");
		CHECK(*fixture.imports == 1);
		CHECK(VirtualFileSystem::get()->exists(path("Imported") + "/cached.txt.text.aqcache"));
		CHECK(VirtualFileSystem::get()->read_text_file(path("Imported/.gitignore")) == "*\n");

		AssetLibrary::get()->clear();
		CHECK(Fixture::load("cached.txt") == "ONE!");
		CHECK(*fixture.imports == 1);

		write("cached.txt", "three");
		AssetLibrary::get()->clear();
		CHECK(Fixture::load("cached.txt") == "THREE!");
		CHECK(*fixture.imports == 2);
	}

	TEST_CASE("a changed dependency or importer version imports again") {
		Fixture fixture;
		Fixture::use_imported_folder();
		write("main.txt", "main");
		write("extra.txt", "+a");
		const AssetKey key{ .type = "text", .path = path("main.txt"), .variant = "extra.txt" };

		CHECK(*AssetLibrary::get()->load_now<std::string>(key).get() == "MAIN+a!");
		AssetLibrary::get()->clear();
		CHECK(*AssetLibrary::get()->load_now<std::string>(key).get() == "MAIN+a!");
		CHECK(*fixture.imports == 1);

		write("extra.txt", "+bb");
		AssetLibrary::get()->clear();
		CHECK(*AssetLibrary::get()->load_now<std::string>(key).get() == "MAIN+bb!");
		CHECK(*fixture.imports == 2);

		fixture.types.clear();
		fixture.types.push_back(AssetLibrary::get()->add_type(fixture.text_type(2)));
		AssetLibrary::get()->clear();
		CHECK(*AssetLibrary::get()->load_now<std::string>(key).get() == "MAIN+bb!");
		CHECK(*fixture.imports == 3);
	}

	TEST_CASE("a broken entry in the Imported folder is imported again") {
		Fixture fixture;
		Fixture::use_imported_folder();
		write("broken.txt", "fine");
		CHECK(Fixture::load("broken.txt") == "FINE!");
		VirtualFileSystem::get()->write_text_file(path("Imported") + "/broken.txt.text.aqcache", "garbage");

		AssetLibrary::get()->clear();
		CHECK(Fixture::load("broken.txt") == "FINE!");
		CHECK(*fixture.imports == 2);
	}

	TEST_CASE("a changed file reloads into the same handle") {
		Fixture fixture;
		write("live.txt", "old");
		AssetRef<std::string> text = AssetLibrary::get()->load_now<std::string>(text_key("live.txt"));
		int changed = 0;
		AssetLibrary::get()->on_changed.connect([&changed](const AssetKey &) { ++changed; });

		AssetLibrary::get()->poll_changes();
		AssetLibrary::get()->finish_loading();
		CHECK(changed == 0);

		write("live.txt", "newer");
		AssetLibrary::get()->poll_changes();
		AssetLibrary::get()->finish_loading();
		CHECK(*text.get() == "NEWER!");
		CHECK(changed == 1);
	}

	TEST_CASE("a failed asset is tried again once its file shows up") {
		Fixture fixture;
		AssetRef<std::string> text = AssetLibrary::get()->load_now<std::string>(text_key("later.txt"));
		CHECK(text.has_failed());

		write("later.txt", "here");
		AssetLibrary::get()->poll_changes();
		AssetLibrary::get()->finish_loading();
		REQUIRE(text.is_ready());
		CHECK(*text.get() == "HERE!");
	}

	TEST_CASE("reimport imports again even when nothing changed") {
		Fixture fixture;
		Fixture::use_imported_folder();
		write("again.txt", "again");
		CHECK(Fixture::load("again.txt") == "AGAIN!");

		AssetLibrary::get()->reimport(path("again.txt"));
		AssetLibrary::get()->finish_loading();
		CHECK(*fixture.imports == 2);
	}

	TEST_CASE("replace hands a new value to every handle, saved stops the poll from reloading it") {
		Fixture fixture;
		write("edited.txt", "before");
		AssetRef<std::string> text = AssetLibrary::get()->load_now<std::string>(text_key("edited.txt"));

		write("edited.txt", "written by the editor");
		AssetLibrary::get()->replace(text_key("edited.txt"), std::make_shared<std::string>("edited in memory"));
		CHECK(*text.get() == "edited in memory");

		AssetLibrary::get()->poll_changes();
		AssetLibrary::get()->finish_loading();
		CHECK(*text.get() == "edited in memory");
	}

	TEST_CASE("import_folder fills the Imported folder without loading anything") {
		Fixture fixture;
		Fixture::use_imported_folder();
		write("a.txt", "a");
		write("b.txt", "b");
		write("notes.md", "not text");

		AssetLibrary::get()->import_folder(std::string(K_ROOT));
		Foundation::JobSystem::get()->wait_for_all();
		CHECK(*fixture.imports == 2);
		CHECK(AssetLibrary::get()->get_importing_count() == 0);
		CHECK(AssetLibrary::get()->get_pending_count() == 0);

		CHECK(Fixture::load("a.txt") == "A!");
		CHECK(*fixture.imports == 2);
	}

	TEST_CASE("clear throws away loads that are still running") {
		Fixture fixture;
		write("dropped.txt", "dropped");
		AssetRef<std::string> text = AssetLibrary::get()->load<std::string>(text_key("dropped.txt"));
		AssetLibrary::get()->clear();
		Foundation::JobSystem::get()->wait_for_all();
		AssetLibrary::get()->update();
		CHECK(text.is_loading());
	}

	TEST_CASE("from_value wraps something made in code") {
		AssetRef<std::string> made = AssetRef<std::string>::from_value(std::make_shared<std::string>("made"));
		CHECK(made.is_ready());
		CHECK(made.get_key().is_empty());
		CHECK(*made.get() == "made");
		CHECK(AssetRef<std::string>::from_value(nullptr).is_empty());
	}
}

TEST_SUITE("AssetLibrary sub-assets and generated assets") {
	TEST_CASE("a sub-asset is extracted from its parent and follows its reloads") {
		Fixture fixture;
		fixture.types.push_back(AssetLibrary::get()->add_type({
			.id = "letter",
			.version = 1,
			.extensions = {},
			.default_variant = {},
			.label = {},
			.import = {},
			.read = {},
			.finish = {},
			.summarize = {},
			.generated = false,
			.parent = "text",
			.extract = [](const AssetKey &key, const Ref<void> &parent) -> Ref<void> {
				const std::string &text = *std::static_pointer_cast<std::string>(parent);
				const Usize index = std::stoul(key.variant);
				return index < text.size() ? std::make_shared<char>(text[index]) : nullptr;
			},
			.needs = {},
		}));
		write("word.txt", "abc");
		const auto letter = [](std::string_view index) {
			return AssetKey{ .type = "letter", .path = path("word.txt"), .variant = std::string(index) };
		};

		AssetRef<char> second = AssetLibrary::get()->load<char>(letter("1"));
		CHECK(second.is_loading());
		AssetLibrary::get()->finish_loading();
		REQUIRE(second.is_ready());
		CHECK(*second.get() == 'B');
		CHECK(AssetLibrary::get()->load<char>(letter("9")).has_failed());

		write("word.txt", "xyzw");
		AssetLibrary::get()->poll_changes();
		AssetLibrary::get()->finish_loading();
		CHECK(*second.get() == 'Y');
	}

	TEST_CASE("a generated asset needs no file") {
		Fixture fixture;
		fixture.types.push_back(AssetLibrary::get()->add_type({
			.id = "number",
			.version = 1,
			.extensions = {},
			.default_variant = {},
			.label = {},
			.import = {},
			.read = [](const AssetKey &key, std::span<const Uint8> bytes) -> Ref<void> {
				return bytes.empty() ? std::make_shared<int>(std::stoi(key.path) * 2) : nullptr;
			},
			.finish = {},
			.summarize = {},
			.generated = true,
			.parent = {},
			.extract = {},
			.needs = {},
		}));
		AssetRef<int> doubled = AssetLibrary::get()->load_now<int>({ .type = "number", .path = "21", .variant = {} });
		REQUIRE(doubled.is_ready());
		CHECK(*doubled.get() == 42);
	}
}
