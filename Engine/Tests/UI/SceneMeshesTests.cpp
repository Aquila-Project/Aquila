#include <doctest.h>

#include "GpuTestSupport.h"

#include "Aquila/Foundation/FrameScheduler.h"
#include "Aquila/Foundation/JobSystem.h"
#include "Aquila/Assets/AssetLibrary.h"
#include "Aquila/Graphics/Assets/GraphicsAssets.h"
#include "Aquila/Graphics/Material/Material.h"
#include "Aquila/Graphics/Material/MaterialFactory.h"
#include "Aquila/GFX/GfxMesh.h"
#include "Aquila/Graphics/Resources/Mesh.h"
#include "Aquila/Graphics/Resources/ProceduralMeshes.h"
#include "Aquila/Rendering/GpuMeshCache.h"
#include "Aquila/Rendering/SceneFrameData.h"
#include "Aquila/Scene/Components/MeshComponent.h"
#include "Aquila/Scene/Components/MetadataComponent.h"
#include "Aquila/Scene/Components/TransformComponent.h"
#include "Aquila/Scene/EntityManager.h"
#include "Aquila/Scene/Scene.h"

using namespace Aquila;
using Assets::AssetLibrary;
using Graphics::Material;
using Graphics::ParameterType;
using Graphics::TextureReference;
using SceneManagement::Entity;
using SceneManagement::Components::MeshComponent;
using SceneManagement::Components::MetadataComponent;
using SceneManagement::Components::TransformComponent;

namespace {

constexpr std::string_view K_MOUNT = "/scene-meshes-tests";

struct RenderFixture {
	GFX::GfxContext &ctx = *test_gpu().ctx;
	std::filesystem::path dir;
	bool owns_jobs = false;
	bool owns_scheduler = false;
	bool owns_assets = false;
	bool owns_materials = false;
	std::vector<Foundation::Registration> asset_types;

	RenderFixture() {
		dir = std::filesystem::temp_directory_path() /
			("aquila-scene-meshes-tests-" +
			 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
		std::filesystem::create_directories(dir);
		test_vfs().mount(std::string(K_MOUNT), std::make_shared<Platform::Filesystem::NativeFileSystem>(dir.string()));

		owns_jobs = !Foundation::JobSystem::is_initialized();
		if (owns_jobs) {
			Foundation::JobSystem::init(1);
		}
		owns_scheduler = !Foundation::FrameScheduler::is_initialized();
		if (owns_scheduler) {
			Foundation::FrameScheduler::init();
		}
		owns_assets = !AssetLibrary::is_initialized();
		if (owns_assets) {
			AssetLibrary::init();
			asset_types = Graphics::add_graphics_asset_types(*AssetLibrary::get(), &ctx);
		}
		owns_materials = !Graphics::MaterialFactory::is_initialized();
		if (owns_materials) {
			Graphics::MaterialFactory::init();
		}
		Rendering::SceneFrameData::init(ctx, 64, 64);
	}

	~RenderFixture() {
		ctx.wait_idle();
		Rendering::SceneFrameData::shutdown();
		if (owns_assets) {
			asset_types.clear();
			AssetLibrary::shutdown();
		}
		if (owns_materials) {
			Graphics::MaterialFactory::shutdown();
		}
		if (owns_scheduler) {
			Foundation::FrameScheduler::shutdown();
		}
		if (owns_jobs) {
			Foundation::JobSystem::shutdown();
		}
		test_vfs().unmount(std::string(K_MOUNT));
		std::error_code error;
		std::filesystem::remove_all(dir, error);
	}

	AQUILA_NONCOPYABLE(RenderFixture);
	AQUILA_NONMOVEABLE(RenderFixture);

	std::string write_tga(const std::string &name, Uint8 r, Uint8 g, Uint8 b) const {
		std::array<Uint8, 18> header{};
		header[2] = 2;
		header[12] = 2;
		header[14] = 2;
		header[16] = 32;
		header[17] = 8;
		std::ofstream file(dir / name, std::ios::binary);
		file.write(reinterpret_cast<const char *>(header.data()), header.size());
		for (int pixel = 0; pixel < 4; ++pixel) {
			const std::array<Uint8, 4> bgra = { b, g, r, 255 };
			file.write(reinterpret_cast<const char *>(bgra.data()), bgra.size());
		}
		return std::string(K_MOUNT) + "/" + name;
	}
};

void check_vec3(const Option<Vec3> &actual, const Vec3 &expected) {
	REQUIRE(actual.has_value());
	CHECK(actual->x == doctest::Approx(expected.x));
	CHECK(actual->y == doctest::Approx(expected.y));
	CHECK(actual->z == doctest::Approx(expected.z));
}

Assets::AssetRef<Graphics::Resources::Mesh> cube() {
	return AssetLibrary::get()->load_now<Graphics::Resources::Mesh>(
		Graphics::Resources::MeshSource::procedural("cube").to_key());
}

Entity add_cube(SceneManagement::Scene &scene, const std::string &name, const Vec3 &position) {
	Entity entity = scene.get_entity_manager()->create_entity(name);
	entity.add_component<MeshComponent>().set_mesh(cube());
	entity.get_component<TransformComponent>().set_local_position(position);
	return entity;
}

}

TEST_SUITE("Scene meshes") {
	TEST_CASE("a material's average emission follows its edits and its emission map loading") {
		RenderFixture fixture;
		Ref<Material> material = Material::create(fixture.ctx, nullptr);
		material->register_parameter("emissiveColor", ParameterType::Color, UINT32_MAX);
		material->register_parameter("emissiveIntensity", ParameterType::Float, UINT32_MAX);
		material->register_parameter("emissiveMap", ParameterType::Texture2D, UINT32_MAX, 3);

		material->set_value("emissiveColor", Vec4(1.F, 0.5F, 0.25F, 1.F));
		material->set_value("emissiveIntensity", 100.F);
		check_vec3(material->get_average_emission(), Vec3(100.F, 50.F, 25.F));

		material->set_value("emissiveIntensity", 200.F);
		check_vec3(material->get_average_emission(), Vec3(200.F, 100.F, 50.F));

		Graphics::MaterialData data = material->get_data();
		data.values["emissiveIntensity"] = 10.F;
		material->apply(data);
		check_vec3(material->get_average_emission(), Vec3(10.F, 5.F, 2.5F));

		const std::string red = fixture.write_tga("red.tga", 255, 0, 0);
		material->set_value("emissiveMap", TextureReference{ red });
		check_vec3(material->get_average_emission(), Vec3(0.F));

		AssetLibrary::get()->finish_loading();
		check_vec3(material->get_average_emission(), Vec3(10.F, 0.F, 0.F));

		material->set_value("emissiveMap", TextureReference{});
		check_vec3(material->get_average_emission(), Vec3(10.F, 5.F, 2.5F));
	}

	TEST_CASE("an image is imported once into the Imported folder and uploaded with its average color") {
		RenderFixture fixture;
		const std::string imported_dir = std::string(K_MOUNT) + "/Imported";
		AssetLibrary::get()->set_import_directory(imported_dir);
		const std::string path = fixture.write_tga("green.tga", 0, 255, 0);

		const Ref<Graphics::TextureAsset> texture =
			AssetLibrary::get()->load_now<Graphics::TextureAsset>(Graphics::texture_key(path, true)).get();
		REQUIRE(texture != nullptr);
		CHECK(texture->texture != nullptr);
		CHECK(texture->average.x == doctest::Approx(0.F));
		CHECK(texture->average.y == doctest::Approx(1.F));
		CHECK(Platform::Filesystem::VirtualFileSystem::get()->exists(imported_dir + path.substr(K_MOUNT.size()) +
																	 ".texture.srgb.aqcache"));
		AssetLibrary::get()->set_import_directory({});
	}

	TEST_CASE("a mesh is uploaded once for every system, and again once it changes") {
		RenderFixture fixture;
		const auto make = [](const char *generator) {
			auto mesh = std::make_shared<Graphics::Resources::Mesh>(generator);
			mesh->set_data(*Graphics::Resources::MeshGenerators::instance().generate(
				Graphics::Resources::MeshSource::procedural(generator)));
			return mesh;
		};
		const Ref<Graphics::Resources::Mesh> cube_mesh = make("cube");
		const Ref<Graphics::Resources::Mesh> sphere_mesh = make("sphere");
		Rendering::GpuMeshCache cache;

		const std::vector<Ref<Graphics::Resources::Mesh>> meshes = { cube_mesh, sphere_mesh, cube_mesh };
		const std::vector<Ref<GFX::GfxMesh>> first = cache.get(fixture.ctx, meshes);
		REQUIRE(first.size() == 3);
		REQUIRE(first[0] != nullptr);
		REQUIRE(first[1] != nullptr);
		CHECK(first[0] == first[2]);
		CHECK(first[0] != first[1]);
		CHECK(first[0]->get_index_count() == cube_mesh->get_index_count());
		CHECK(first[1]->get_index_count() == sphere_mesh->get_index_count());
		CHECK(cache.get(fixture.ctx, cube_mesh) == first[0]);

		cube_mesh->set_data(*Graphics::Resources::MeshGenerators::instance().generate(
			Graphics::Resources::MeshSource::procedural("plane")));
		const Ref<GFX::GfxMesh> changed = cache.get(fixture.ctx, cube_mesh);
		CHECK(changed != first[0]);
		CHECK(changed->get_index_count() == cube_mesh->get_index_count());
		CHECK(cache.get(fixture.ctx, sphere_mesh) == first[1]);
	}

	TEST_CASE("frame data lists every visible mesh once, with its world matrix and box") {
		RenderFixture fixture;
		SceneManagement::Scene scene("Meshes");
		SceneManagement::EntityManager &entities = *scene.get_entity_manager();

		Entity shown = add_cube(scene, "Shown", Vec3(0.F, 0.F, 5.F));
		Entity parent = entities.create_entity("Parent");
		parent.get_component<TransformComponent>().set_local_position(Vec3(10.F, 0.F, 0.F));
		Entity moved = add_cube(scene, "Moved", Vec3(0.F, 2.F, 0.F));
		entities.add_child(parent, moved);
		moved.get_component<MeshComponent>().cast_shadows = false;

		Entity hidden_parent = entities.create_entity("Hidden Parent");
		hidden_parent.get_component<MetadataComponent>().set_visible(false);
		Entity under_hidden = add_cube(scene, "Under Hidden", Vec3(0.F));
		entities.add_child(hidden_parent, under_hidden);
		add_cube(scene, "Hidden", Vec3(0.F)).get_component<MetadataComponent>().set_visible(false);
		entities.create_entity("Empty Mesh").add_component<MeshComponent>();

		scene.update_transform_hierarchy();
		Rendering::SceneFrameData::get()->update(scene, 0.F, 0, Rendering::RenderView{}, 1.F);

		const std::vector<Rendering::MeshDraw> &meshes = Rendering::SceneFrameData::get()->get_meshes();
		REQUIRE(meshes.size() == 2);
		const auto find = [&](Entity entity) -> const Rendering::MeshDraw * {
			const auto it = std::ranges::find(meshes, entity.get_handle(), &Rendering::MeshDraw::entity);
			return it == meshes.end() ? nullptr : &*it;
		};

		const Rendering::MeshDraw *shown_draw = find(shown);
		REQUIRE(shown_draw != nullptr);
		CHECK(shown_draw->mesh == shown.get_component<MeshComponent>().mesh.get());
		REQUIRE(shown_draw->gpu_mesh != nullptr);
		CHECK(shown_draw->gpu_mesh->get_index_count() == shown_draw->mesh->get_index_count());
		CHECK(shown_draw->material == nullptr);
		CHECK(shown_draw->cast_shadows);
		CHECK(shown_draw->bounds.center().z == doctest::Approx(5.F));

		const Rendering::MeshDraw *moved_draw = find(moved);
		REQUIRE(moved_draw != nullptr);
		CHECK_FALSE(moved_draw->cast_shadows);
		CHECK(moved_draw->model[3].x == doctest::Approx(10.F));
		CHECK(moved_draw->bounds.center().x == doctest::Approx(10.F));
		CHECK(moved_draw->bounds.center().y == doctest::Approx(2.F));
		CHECK(moved_draw->bounds.extent().x == doctest::Approx(0.5F));
		CHECK(moved_draw->gpu_mesh == shown_draw->gpu_mesh);
	}
}
