#include <doctest.h>

#include "Aquila/Foundation/Math/Math.h"
#include "Aquila/Foundation/Text/StringUtils.h"
#include "Aquila/Graphics/Material/MaterialData.h"
#include "Aquila/Graphics/Resources/Mesh.h"
#include "Aquila/Graphics/Resources/MeshImporter.h"
#include "../Support/TestAssetLibrary.h"
#include "Aquila/Graphics/Resources/ProceduralMeshes.h"
#include "Aquila/Platform/Filesystem/NativeFileSystem.h"
#include "Aquila/Platform/Filesystem/VirtualFileSystem.h"
#include "Aquila/Scene/Components/CameraComponent.h"
#include "Aquila/Scene/Components/LightComponent.h"
#include "Aquila/Scene/Components/MaterialComponent.h"
#include "Aquila/Scene/Components/MeshComponent.h"
#include "Aquila/Scene/Components/MetadataComponent.h"
#include "Aquila/Scene/Components/UnpackedModelComponent.h"
#include "Aquila/Scene/Components/SceneNodeComponent.h"
#include "Aquila/Scene/Components/ScriptComponent.h"
#include "Aquila/Scene/Components/TransformComponent.h"
#include "Aquila/Scene/EntityManager.h"
#include "Aquila/Scene/ModelInstances.h"
#include "Aquila/Scene/Scene.h"

using namespace Aquila;
using namespace Aquila::Graphics::Resources;
using namespace Aquila::SceneManagement;
using namespace Aquila::SceneManagement::Components;
using Aquila::Assets::AssetLibrary;
using Aquila::Assets::AssetRef;
using Aquila::Tests::test_asset_library;

namespace {

const std::string &scene_dir() {
	static const std::string dir = [] {
		auto path = std::filesystem::temp_directory_path() / "aquila-mesh-tests";
		std::filesystem::create_directories(path);
		if (!Platform::Filesystem::VirtualFileSystem::is_initialized()) {
			Platform::Filesystem::VirtualFileSystem::init();
		}
		Platform::Filesystem::VirtualFileSystem::get()->mount(
			"/mesh-tests", std::make_shared<Platform::Filesystem::NativeFileSystem>(path.string()));
		return std::string("/mesh-tests");
	}();
	return dir;
}

std::vector<Entity> find_all(Scene &scene, std::string_view name) {
	std::vector<Entity> found;
	for (auto handle : scene.get_registry().view<MetadataComponent>()) {
		Entity entity(handle, &scene);
		const std::string &entity_name = entity.get_component<MetadataComponent>().get_name();
		if (entity_name == name || entity_name.starts_with(std::string(name) + " (")) {
			found.push_back(entity);
		}
	}
	return found;
}

Entity find(Scene &scene, std::string_view name) {
	for (auto handle : scene.get_registry().view<MetadataComponent>()) {
		Entity entity(handle, &scene);
		if (entity.get_component<MetadataComponent>().get_name() == name) {
			return entity;
		}
	}
	return {};
}

Usize count_bad_uv_triangles(const MeshData &data) {
	Usize bad = 0;
	for (Usize i = 0; i + 2 < data.indices.size(); i += 3) {
		const std::array<const RHI::Vertex *, 3> corners = { &data.vertices[data.indices[i]],
															 &data.vertices[data.indices[i + 1]],
															 &data.vertices[data.indices[i + 2]] };
		const Vec3 e1 = corners[1]->pos - corners[0]->pos;
		const Vec3 e2 = corners[2]->pos - corners[0]->pos;
		const Vec2 d1 = corners[1]->texcoord - corners[0]->texcoord;
		const Vec2 d2 = corners[2]->texcoord - corners[0]->texcoord;
		const F32 det = d1.x * d2.y - d2.x * d1.y;
		const Vec3 face_normal = Math::cross(e1, e2);
		if (Math::abs(det) < 1e-10F || Math::length(face_normal) < 1e-10F) {
			++bad;
			continue;
		}
		const Vec3 along_u = (e1 * d2.y - e2 * d1.y) / det;
		const Vec3 image_up = (e1 * d2.x - e2 * d1.x) / det;
		const bool side = Math::abs(Math::normalize(face_normal).y) < 0.5F;

		bool ok = Math::dot(Math::cross(face_normal, image_up), along_u) > 0.F && (!side || image_up.y > 0.F);
		for (const RHI::Vertex *vertex : corners) {
			const Vec3 tangent = Vec3(vertex->tangent);
			ok = ok && Math::dot(vertex->normals, face_normal) > 0.F && Math::abs(vertex->tangent.w) == 1.F &&
				Math::abs(Math::length(tangent) - 1.F) < 1e-4F && Math::dot(tangent, along_u) > 0.F &&
				Math::dot(Math::cross(vertex->normals, tangent) * vertex->tangent.w, image_up) > 0.F;
		}
		bad += ok ? 0 : 1;
	}
	return bad;
}

Usize count_inside_out_triangles(const MeshData &data) {
	Usize bad = 0;
	for (Usize i = 0; i + 2 < data.indices.size(); i += 3) {
		const std::array<const RHI::Vertex *, 3> corners = { &data.vertices[data.indices[i]],
															 &data.vertices[data.indices[i + 1]],
															 &data.vertices[data.indices[i + 2]] };
		const Vec3 e1 = corners[1]->pos - corners[0]->pos;
		const Vec3 e2 = corners[2]->pos - corners[0]->pos;
		const Vec2 d1 = corners[1]->texcoord - corners[0]->texcoord;
		const Vec2 d2 = corners[2]->texcoord - corners[0]->texcoord;
		const F32 det = d1.x * d2.y - d2.x * d1.y;
		const Vec3 face_normal = Math::cross(e1, e2);
		const Vec3 image_up = (e1 * d2.x - e2 * d1.x) / det;
		bool ok = Math::abs(det) > 1e-10F;
		for (const RHI::Vertex *vertex : corners) {
			ok = ok && Math::dot(vertex->normals, face_normal) > 0.F &&
				Math::dot(Math::cross(vertex->normals, Vec3(vertex->tangent)) * vertex->tangent.w, image_up) > 0.F;
		}
		bad += ok ? 0 : 1;
	}
	return bad;
}

Vec3 primitive_center(const MeshData &data, Usize index) {
	const RHI::GPUMeshPrimitive &primitive = data.primitives[index];
	Vec3 sum(0.F);
	for (Uint32 i = 0; i < primitive.vertex_count; ++i) {
		sum += data.vertices[primitive.first_vertex + i].pos;
	}
	return sum / static_cast<F32>(primitive.vertex_count);
}

void write_test_file(const std::string &name, std::string_view contents) {
	scene_dir();
	const auto path = std::filesystem::temp_directory_path() / "aquila-mesh-tests" / name;
	std::filesystem::create_directories(path.parent_path());
	std::ofstream(path, std::ios::binary).write(contents.data(), static_cast<std::streamsize>(contents.size()));
}

void remove_test_files(const std::string &name) {
	std::error_code error;
	std::filesystem::remove_all(std::filesystem::temp_directory_path() / "aquila-mesh-tests" / name, error);
}

constexpr std::string_view K_QUAD_DATA_URI =
	"data:application/octet-stream;base64,"
	"AACAvwAAgL8AAAAAAACAPwAAgL8AAAAAAACAPwAAgD8AAAAAAACAvwAAgD8AAAAAAAAAAAAAAAAAAIA/AAAAAAAA"
	"AAAAAIA/AAAAAAAAAAAAAIA/AAAAAAAAAAAAAIA/AACAPwAAAAAAAAAAAACAPwAAgD8AAAAAAAAAAAAAgD8AAIA/"
	"AAAAAAAAAAAAAIA/AACAPwAAAAAAAAAAAACAPwAAAAAAAIA/AACAPwAAgD8AAIA/AAAAAAAAAAAAAAAAAAABAAIA"
	"AAACAAMA";

std::string quad_buffers(std::string_view buffer_uri) {
	return R"("buffers":[{"byteLength":204,"uri":")" + std::string(buffer_uri) +
		R"("}],"bufferViews":[{"buffer":0,"byteLength":48},{"buffer":0,"byteOffset":48,"byteLength":48},)"
		R"({"buffer":0,"byteOffset":96,"byteLength":64},{"buffer":0,"byteOffset":160,"byteLength":32},)"
		R"({"buffer":0,"byteOffset":192,"byteLength":12}],"accessors":[)"
		R"({"bufferView":0,"componentType":5126,"count":4,"type":"VEC3","min":[-1,-1,0],"max":[1,1,0]},)"
		R"({"bufferView":1,"componentType":5126,"count":4,"type":"VEC3"},)"
		R"({"bufferView":2,"componentType":5126,"count":4,"type":"VEC4"},)"
		R"({"bufferView":3,"componentType":5126,"count":4,"type":"VEC2"},)"
		R"({"bufferView":4,"componentType":5123,"count":6,"type":"SCALAR"}]})";
}

std::string quad_bin() {
	const std::array<F32, 48> floats = { -1, -1, 0, 1, -1, 0, 1, 1, 0, -1, 1, 0, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1,
										 1,	 0,	 0, 1, 1,  0, 0, 1, 1, 0,  0, 1, 1, 0, 0, 1, 0, 1, 1, 1, 1, 0, 0, 0 };
	const std::array<Uint16, 6> indices = { 0, 1, 2, 0, 2, 3 };
	std::string buffer(sizeof(floats) + sizeof(indices), '\0');
	std::memcpy(buffer.data(), floats.data(), sizeof(floats));
	std::memcpy(buffer.data() + sizeof(floats), indices.data(), sizeof(indices));
	return buffer;
}

std::string quad_gltf(std::string_view buffer_uri, std::string_view nodes = R"([{"mesh":0}])") {
	return R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":)" + std::string(nodes) +
		R"(,"meshes":[{"primitives":[{"attributes":{"POSITION":0,"NORMAL":1,"TANGENT":2,"TEXCOORD_0":3},"indices":4}]}],)" +
		quad_buffers(buffer_uri);
}

std::string two_material_gltf() {
	return R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"name":"Wall","mesh":0}],)"
		   R"("meshes":[{"name":"Wall","primitives":[)"
		   R"({"attributes":{"POSITION":0,"NORMAL":1,"TANGENT":2,"TEXCOORD_0":3},"indices":4,"material":0},)"
		   R"({"attributes":{"POSITION":0,"NORMAL":1,"TANGENT":2,"TEXCOORD_0":3},"indices":4,"material":1}]}],)"
		   R"("materials":[{"name":"Brick","doubleSided":true,"normalTexture":{"index":1},)"
		   R"("pbrMetallicRoughness":{"baseColorFactor":[1,0.5,0.25,1],"metallicFactor":0.25,"roughnessFactor":0.75,)"
		   R"("baseColorTexture":{"index":0}}},)"
		   R"({"name":"Glass","alphaMode":"BLEND","emissiveFactor":[0,1,0],)"
		   R"("pbrMetallicRoughness":{"baseColorFactor":[1,1,1,0.5]}}],)"
		   R"("textures":[{"source":0},{"source":1}],)"
		   R"("images":[{"uri":"textures/brick.png"},{"uri":"textures/brick_normal.png"}],)" +
		quad_buffers(K_QUAD_DATA_URI);
}

constexpr std::string_view K_NODES =
	R"([{"name":"Root","children":[1,2],"scale":[2,2,2]},{"name":"Left","mesh":0},)"
	R"({"name":"Right","mesh":0,"translation":[5,0,0],"rotation":[0,0.7071068,0,0.7071068]}])";

constexpr std::string_view K_MIRRORED_NODES = R"([{"name":"Root","children":[1,2]},{"name":"Plain","mesh":0},)"
											  R"({"name":"Mirrored","mesh":0,"translation":[5,0,0],"scale":[-1,1,1]}])";

const ModelNode *find_node(const Model &model, std::string_view name) {
	const auto it = std::ranges::find(model.nodes, name, &ModelNode::name);
	return it != model.nodes.end() ? &*it : nullptr;
}

const ModelMaterial *material_of(const Model &model, const ModelPart &part) {
	return part.material && *part.material < model.materials.size() ? &model.materials[*part.material] : nullptr;
}

Vec3 world_position(Entity entity) {
	return Vec3(entity.get_component<TransformComponent>().get_world_matrix()[3]);
}

MeshData data_of(const Mesh &mesh) {
	return { .vertices = mesh.get_vertices(), .indices = mesh.get_indices(), .primitives = mesh.get_primitives() };
}

MeshData in_world(const Mesh &mesh, const Mat4 &world) {
	MeshData data = data_of(mesh);
	const glm::mat3 linear(world);
	const glm::mat3 normal = glm::transpose(glm::inverse(linear));
	for (RHI::Vertex &vertex : data.vertices) {
		vertex.pos = Vec3(world * Vec4(vertex.pos, 1.F));
		vertex.normals = Math::normalize(normal * vertex.normals);
		vertex.tangent = Vec4(Math::normalize(linear * Vec3(vertex.tangent)), vertex.tangent.w);
	}
	return data;
}

Vec3 center_of(const MeshData &data) {
	Vec3 sum(0.F);
	for (const RHI::Vertex &vertex : data.vertices) {
		sum += vertex.pos;
	}
	return sum / static_cast<F32>(data.vertices.size());
}

void check_front_quad(const Option<MeshData> &data) {
	REQUIRE(data.has_value());
	REQUIRE(data->indices.size() == 6);
	CHECK(count_bad_uv_triangles(*data) == 0);
	for (const RHI::Vertex &vertex : data->vertices) {
		if (vertex.texcoord.x < 0.5F && vertex.texcoord.y < 0.5F) {
			CHECK(vertex.pos.x > 0.F);
			CHECK(vertex.pos.y > 0.F);
		}
	}
}

}

TEST_SUITE("Procedural meshes") {
	TEST_CASE("every built-in generator builds a mesh from its defaults") {
		for (const char *id : { "cube", "sphere", "cylinder", "plane" }) {
			CAPTURE(id);
			const Option<MeshData> data = MeshGenerators::instance().generate(MeshSource::procedural(id));
			REQUIRE(data.has_value());
			CHECK_FALSE(data->vertices.empty());
			CHECK(data->indices.size() % 3 == 0);
			for (Uint32 index : data->indices) {
				CHECK(index < data->vertices.size());
			}
		}
		CHECK_FALSE(MeshGenerators::instance().generate(MeshSource::procedural("teapot")).has_value());
	}

	TEST_CASE("resolve fills defaults, clamps and drops unknown params") {
		const Option<MeshParams> params =
			MeshGenerators::instance().resolve("sphere", { { "segments", 1.F }, { "rings", 7.6F }, { "bogus", 3.F } });
		REQUIRE(params.has_value());
		CHECK(params->at("radius") == doctest::Approx(0.5F));
		CHECK(params->at("segments") == doctest::Approx(3.F));
		CHECK(params->at("rings") == doctest::Approx(8.F));
		CHECK_FALSE(params->contains("bogus"));
	}

	TEST_CASE("textures read left to right, stay upright and match the tangents") {
		for (const std::string id : { "cube", "sphere", "cylinder", "plane" }) {
			CAPTURE(id);
			const Option<MeshData> data = MeshGenerators::instance().generate(MeshSource::procedural(id));
			REQUIRE(data.has_value());
			CHECK(count_bad_uv_triangles(*data) == 0);
		}
	}

	TEST_CASE("the cube size is the edge length") {
		const Option<MeshData> data =
			MeshGenerators::instance().generate(MeshSource::procedural("cube", { { "size", 2.F } }));
		REQUIRE(data.has_value());
		F32 max_x = 0.F;
		for (const auto &vertex : data->vertices) {
			max_x = std::max(max_x, vertex.pos.x);
		}
		CHECK(max_x == doctest::Approx(1.F));
	}

	TEST_CASE("a mesh measures its surface, scaled per axis") {
		Option<MeshData> cube_data = MeshGenerators::instance().generate(MeshSource::procedural("cube"));
		REQUIRE(cube_data.has_value());
		Mesh cube("cube");
		cube.set_data(std::move(*cube_data));
		const MeshSurface &box = cube.get_surface();
		CHECK(box.get_area() == doctest::Approx(6.F));
		CHECK(box.axis_area.x == doctest::Approx(2.F));
		CHECK(box.axis_area.y == doctest::Approx(2.F));
		CHECK(box.axis_area.z == doctest::Approx(2.F));
		CHECK(box.get_scaled_area(Vec3(2.F, 1.F, 1.F)) == doctest::Approx(10.F));
		CHECK(Math::length(box.center) < 1e-5F);
		CHECK(Math::length(box.half_size - Vec3(0.5F)) < 1e-5F);
		CHECK(cube.get_vertex_count() == 24);
		CHECK(box.positions == 8);

		Option<MeshData> sphere_data = MeshGenerators::instance().generate(MeshSource::procedural("sphere"));
		REQUIRE(sphere_data.has_value());
		Mesh sphere("sphere");
		sphere.set_data(std::move(*sphere_data));
		const MeshSurface &ball = sphere.get_surface();
		CHECK(ball.get_area() == doctest::Approx(Math::PI).epsilon(0.03));
		CHECK(ball.get_scaled_area(Vec3(2.F)) == doctest::Approx(4.F * ball.get_area()));
		CHECK(Math::length(ball.half_size - Vec3(0.5F)) < 1e-4F);
	}

	TEST_CASE("the reflected params edit a MeshParams") {
		const Reflection::TypeInfo *type = MeshGenerators::instance().get_type("sphere");
		REQUIRE(type != nullptr);
		MeshParams params = *MeshGenerators::instance().resolve("sphere", {});
		const Reflection::Property *segments = type->find("Segments");
		REQUIRE(segments != nullptr);
		CHECK(segments->kind == Reflection::PropertyKind::Int);
		CHECK(std::get<Int32>(segments->get(&params)) == 32);
		segments->set(&params, Reflection::PropertyValue{ 1000 });
		CHECK(params.at("segments") == doctest::Approx(256.F));
	}

	TEST_CASE("old procedural paths still load") {
		const Option<MeshSource> sphere = MeshSource::from_legacy_path("procedural://sphere/0.25/12/6");
		REQUIRE(sphere.has_value());
		CHECK(sphere->generator == "sphere");
		CHECK(sphere->params.at("radius") == doctest::Approx(0.25F));
		CHECK(sphere->params.at("segments") == doctest::Approx(12.F));
		CHECK(sphere->params.at("rings") == doctest::Approx(6.F));

		CHECK(MeshSource::from_legacy_path("procedural://cube/0.5")->params.at("size") == doctest::Approx(1.F));
		CHECK(MeshSource::from_legacy_path("procedural://cube")->params.at("size") == doctest::Approx(2.F));
		CHECK_FALSE(MeshSource::from_legacy_path("procedural://teapot").has_value());
		CHECK_FALSE(MeshSource::from_legacy_path("").has_value());

		const Option<MeshSource> model = MeshSource::from_legacy_path("/project/Content/statue.glb");
		REQUIRE(model.has_value());
		CHECK(model->kind == MeshSourceKind::Asset);
		CHECK(model->path == "/project/Content/statue.glb");
	}

	TEST_CASE("changing a mesh bumps its revision") {
		Mesh mesh("Test");
		const Uint64 before = mesh.get_revision();
		mesh.set_data(*MeshGenerators::instance().generate(MeshSource::procedural("cube")));
		CHECK(mesh.get_revision() > before);
		CHECK(mesh.get_primitives().size() == 1);
		CHECK(mesh.get_source().kind == MeshSourceKind::None);
	}
}

TEST_SUITE("Mesh importer") {
	TEST_CASE("an OBJ quad facing +Z comes in upright and not mirrored") {
		write_test_file("quad.obj",
						"v -1 -1 0\nv 1 -1 0\nv 1 1 0\nv -1 1 0\n"
						"vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n"
						"vn 0 0 1\n"
						"f 1/1/1 2/2/1 3/3/1 4/4/1\n");
		check_front_quad(import_mesh(scene_dir() + "/quad.obj"));
	}

	TEST_CASE("an OBJ line next to a face is dropped") {
		write_test_file("line.obj",
						"v -1 -1 0\nv 1 -1 0\nv 1 1 0\nv -1 1 0\n"
						"vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n"
						"vn 0 0 1\n"
						"f 1/1/1 2/2/1 3/3/1 4/4/1\n"
						"l 1 3\n");
		const Option<MeshData> data = import_mesh(scene_dir() + "/line.obj");
		REQUIRE(data.has_value());
		CHECK(data->indices.size() == 6);
	}

	TEST_CASE("a glTF quad with its own tangents comes in upright and not mirrored") {
		write_test_file("quad.gltf", quad_gltf(K_QUAD_DATA_URI));
		check_front_quad(import_mesh(scene_dir() + "/quad.gltf"));
	}

	TEST_CASE("glTF node transforms move, turn and scale their meshes, parents included") {
		write_test_file("nodes.gltf",
						quad_gltf(K_QUAD_DATA_URI,
								  R"([{"children":[1,2],"scale":[2,2,2]},{"mesh":0},)"
								  R"({"mesh":0,"translation":[5,0,0],"rotation":[0,0.7071068,0,0.7071068]}])"));
		const Option<MeshData> data = import_mesh(scene_dir() + "/nodes.gltf");
		REQUIRE(data.has_value());
		REQUIRE(data->primitives.size() == 2);
		CHECK(count_bad_uv_triangles(*data) == 0);
		CHECK(Math::length(primitive_center(*data, 1) - primitive_center(*data, 0) - Vec3(-10, 0, 0)) < 1e-4F);
		const RHI::GPUMeshPrimitive &turned = data->primitives[1];
		for (Uint32 i = 0; i < turned.vertex_count; ++i) {
			CHECK(Math::length(data->vertices[turned.first_vertex + i].normals - Vec3(-1, 0, 0)) < 1e-4F);
		}
		const RHI::GPUMeshPrimitive &scaled = data->primitives[0];
		for (Uint32 i = 0; i < scaled.vertex_count; ++i) {
			CHECK(Math::abs(Math::abs(data->vertices[scaled.first_vertex + i].pos.y) - 2.F) < 1e-4F);
		}
	}

	TEST_CASE("a mirrored glTF node keeps its triangles facing the right way") {
		write_test_file("mirrored.gltf",
						quad_gltf(K_QUAD_DATA_URI,
								  R"([{"children":[1,2]},{"mesh":0},)"
								  R"({"mesh":0,"translation":[5,0,0],"scale":[-1,1,1]}])"));
		const Option<MeshData> data = import_mesh(scene_dir() + "/mirrored.gltf");
		REQUIRE(data.has_value());
		REQUIRE(data->primitives.size() == 2);
		CHECK(count_inside_out_triangles(*data) == 0);
		CHECK(Math::length(primitive_center(*data, 1) - primitive_center(*data, 0) - Vec3(-5, 0, 0)) < 1e-4F);
	}

	TEST_CASE("a glTF finds its .bin next to it in the VFS, not in the working directory") {
		write_test_file("external/quad.bin", quad_bin());
		write_test_file("external/quad.gltf", quad_gltf("quad.bin"));
		check_front_quad(import_mesh(scene_dir() + "/external/quad.gltf"));
	}

	TEST_CASE("a glTF whose .bin is missing does not import") {
		write_test_file("lonely/quad.gltf", quad_gltf("quad.bin"));
		CHECK_FALSE(import_mesh(scene_dir() + "/lonely/quad.gltf").has_value());
	}
}

TEST_SUITE("Imported folder") {
	TEST_CASE("a model is imported once into the Imported folder, which watches the .bin it read") {
		AssetLibrary &library = test_asset_library();
		const std::string imported_dir = scene_dir() + "/Imported";
		remove_test_files("Imported");
		write_test_file("cached/quad.bin", quad_bin());
		write_test_file("cached/quad.gltf", quad_gltf("quad.bin"));
		library.set_import_directory(imported_dir);
		const Assets::AssetKey key = Graphics::model_key(scene_dir() + "/cached/quad.gltf");
		const Uint32 version = library.find_type(key.type)->version;

		const Ref<Model> imported = library.load_now<Model>(key).get();
		REQUIRE(imported != nullptr);
		const Assets::ImportCache cache(imported_dir);
		CHECK(cache.entry_path(key) == imported_dir + "/cached/quad.gltf.model.aqcache");
		CHECK(cache.is_fresh(key, version));

		library.clear();
		const Ref<Model> cached = library.load_now<Model>(key).get();
		REQUIRE(cached != nullptr);
		REQUIRE(cached->parts.size() == imported->parts.size());
		const Mesh &before = *imported->parts[0].mesh;
		const Mesh &after = *cached->parts[0].mesh;
		CHECK(after.get_vertices().size() == before.get_vertices().size());
		CHECK(after.get_surface().get_area() == doctest::Approx(before.get_surface().get_area()));
		CHECK(after.get_source() == before.get_source());

		write_test_file("cached/quad.bin", quad_bin() + std::string(4, '\0'));
		CHECK_FALSE(cache.is_fresh(key, version));
	}
}

TEST_SUITE("Model import") {
	TEST_CASE("a model keeps its nodes and their transforms, a mesh used twice is one part") {
		write_test_file("split/nodes.gltf", quad_gltf(K_QUAD_DATA_URI, K_NODES));
		const Option<Model> model = import_model(scene_dir() + "/split/nodes.gltf");
		REQUIRE(model.has_value());
		REQUIRE(model->parts.size() == 1);
		const Mesh &quad = *model->parts[0].mesh;
		REQUIRE(quad.get_vertices().size() == 4);
		for (const RHI::Vertex &vertex : quad.get_vertices()) {
			CHECK(Math::abs(Math::abs(vertex.pos.y) - 1.F) < 1e-4F);
		}
		CHECK(count_bad_uv_triangles(data_of(quad)) == 0);

		const ModelNode *root = find_node(*model, "Root");
		const ModelNode *left = find_node(*model, "Left");
		const ModelNode *right = find_node(*model, "Right");
		REQUIRE(root != nullptr);
		REQUIRE(left != nullptr);
		REQUIRE(right != nullptr);
		CHECK(root == &model->nodes[0]);
		CHECK(root->children.size() == 2);
		CHECK(Math::length(root->scale - Vec3(2.F)) < 1e-4F);
		CHECK(left->meshes == std::vector<Uint32>{ 0 });
		CHECK(right->meshes == std::vector<Uint32>{ 0 });
		CHECK(Math::length(right->position - Vec3(-5, 0, 0)) < 1e-4F);
		CHECK(Math::length(right->rotation * Vec3(0, 0, 1) - Vec3(-1, 0, 0)) < 1e-4F);
	}

	TEST_CASE("each glTF primitive is a part with the file's material") {
		write_test_file("split/materials.gltf", two_material_gltf());
		const Option<Model> model = import_model(scene_dir() + "/split/materials.gltf");
		REQUIRE(model.has_value());
		REQUIRE(model->parts.size() == 2);
		const ModelMaterial *brick = material_of(*model, model->parts[0]);
		const ModelMaterial *glass = material_of(*model, model->parts[1]);
		REQUIRE(brick != nullptr);
		REQUIRE(glass != nullptr);
		CHECK(brick->name == "Brick");
		CHECK(glass->name == "Glass");

		const Graphics::MaterialData &b = brick->data;
		CHECK(b.shader == Graphics::STANDARD_SHADER);
		CHECK(b.double_sided);
		CHECK(b.blend_mode == Graphics::BlendMode::Opaque);
		REQUIRE(b.values.contains("baseColor"));
		CHECK(Math::length(std::get<Vec4>(b.values.at("baseColor")) - Vec4(1, 0.5F, 0.25F, 1)) < 1e-4F);
		CHECK(std::get<F32>(b.values.at("metallic")) == doctest::Approx(0.25F));
		CHECK(std::get<F32>(b.values.at("roughness")) == doctest::Approx(0.75F));
		CHECK(std::get<Graphics::TextureReference>(b.values.at("baseColorMap")).path ==
			  scene_dir() + "/split/textures/brick.png");
		CHECK(std::get<Graphics::TextureReference>(b.values.at("normalMap")).path ==
			  scene_dir() + "/split/textures/brick_normal.png");
		CHECK_FALSE(b.values.contains("emissiveIntensity"));

		const Graphics::MaterialData &g = glass->data;
		CHECK(g.blend_mode == Graphics::BlendMode::Transparent);
		CHECK(std::get<Vec4>(g.values.at("baseColor")).w == doctest::Approx(0.5F));
		CHECK(Math::length(std::get<Vec3>(g.values.at("emissiveColor")) - Vec3(0, 1, 0)) < 1e-4F);
		CHECK(std::get<F32>(g.values.at("emissiveIntensity")) > 0.F);
		CHECK_FALSE(g.values.contains("baseColorMap"));
	}

	TEST_CASE("a mesh under a mirrored node is its own part and every node keeps a positive scale") {
		write_test_file("split/mirrored.gltf", quad_gltf(K_QUAD_DATA_URI, K_MIRRORED_NODES));
		const Option<Model> model = import_model(scene_dir() + "/split/mirrored.gltf");
		REQUIRE(model.has_value());
		CHECK(model->parts.size() == 2);
		const ModelNode *plain = find_node(*model, "Plain");
		const ModelNode *mirrored = find_node(*model, "Mirrored");
		REQUIRE(plain != nullptr);
		REQUIRE(mirrored != nullptr);
		REQUIRE(plain->meshes.size() == 1);
		REQUIRE(mirrored->meshes.size() == 1);
		CHECK(plain->meshes[0] != mirrored->meshes[0]);
		for (const ModelNode &node : model->nodes) {
			CHECK(node.scale.x > 0.F);
			CHECK(node.scale.y > 0.F);
			CHECK(node.scale.z > 0.F);
		}
	}

	TEST_CASE("a file that isn't a model doesn't import") {
		write_test_file("split/broken.gltf", "{ not a model");
		CHECK_FALSE(import_model(scene_dir() + "/split/broken.gltf").has_value());
		CHECK_FALSE(import_model(scene_dir() + "/split/missing.gltf").has_value());
	}
}

TEST_SUITE("Model instances") {
	TEST_CASE("a placed model is an entity per node under a root named after the file") {
		test_asset_library();
		const std::string path = scene_dir() + "/split/placed.gltf";
		write_test_file("split/placed.gltf", quad_gltf(K_QUAD_DATA_URI, K_NODES));
		remove_test_files("split/placed_Materials");
		Scene scene("Models");
		const Entity root = instantiate_model(scene, path);
		REQUIRE(root.is_valid());
		CHECK(root.get_component<MetadataComponent>().get_name() == "placed");
		REQUIRE(root.has_component<UnpackedModelComponent>());
		CHECK(root.get_component<UnpackedModelComponent>().path == path);
		CHECK_FALSE(root.has_component<MeshComponent>());

		Entity left = find(scene, "Left");
		Entity right = find(scene, "Right");
		REQUIRE(left.is_valid());
		REQUIRE(right.is_valid());
		CHECK(right.get_component<SceneNodeComponent>().parent == root);
		CHECK(left.get_component<SceneNodeComponent>().parent == root);
		const auto &mesh = right.get_component<MeshComponent>();
		REQUIRE(mesh.is_valid());
		CHECK(mesh.get_source() == MeshSource::asset(path, 0));
		CHECK(left.get_component<MeshComponent>().mesh == mesh.mesh);
		REQUIRE(right.has_component<MaterialComponent>());
		CHECK(right.get_component<MaterialComponent>().asset == scene_dir() + "/split/placed_Materials/Material.aqmat");
		CHECK(left.get_component<MaterialComponent>().asset == right.get_component<MaterialComponent>().asset);
		CHECK_FALSE(right.has_component<UnpackedModelComponent>());

		scene.update_transform_hierarchy();
		CHECK(Math::length(world_position(left)) < 1e-4F);
		CHECK(Math::length(world_position(right) - Vec3(-10, 0, 0)) < 1e-4F);
	}

	TEST_CASE("a node with several parts gets a child per part, named after its material") {
		test_asset_library();
		const std::string path = scene_dir() + "/split/wall.gltf";
		write_test_file("split/wall.gltf", two_material_gltf());
		remove_test_files("split/wall_Materials");
		Scene scene("Models");
		const Entity root = instantiate_model(scene, path, {});
		REQUIRE(root.is_valid());
		CHECK_FALSE(root.has_component<MeshComponent>());
		CHECK(root.get_component<SceneNodeComponent>().children.size() == 2);

		Entity brick = find(scene, "Brick");
		Entity glass = find(scene, "Glass");
		REQUIRE(brick.is_valid());
		REQUIRE(glass.is_valid());
		CHECK(brick.get_component<SceneNodeComponent>().parent == root);
		CHECK(brick.get_component<MeshComponent>().get_source() == MeshSource::asset(path, 0));
		CHECK(glass.get_component<MeshComponent>().get_source() == MeshSource::asset(path, 1));
		CHECK(brick.get_component<MaterialComponent>().asset == scene_dir() + "/split/wall_Materials/Brick.aqmat");
		CHECK(glass.get_component<MaterialComponent>().asset == scene_dir() + "/split/wall_Materials/Glass.aqmat");
	}

	TEST_CASE("every file material is written once next to the model and shared by every part using it") {
		test_asset_library();
		remove_test_files("split/shared_Materials");
		const std::string path = scene_dir() + "/split/shared.gltf";
		write_test_file("split/shared.gltf", two_material_gltf());
		Scene scene("Models");
		REQUIRE(instantiate_model(scene, path).is_valid());
		REQUIRE(instantiate_model(scene, path).is_valid());

		const std::string brick_asset = scene_dir() + "/split/shared_Materials/Brick.aqmat";
		const std::vector<Entity> bricks = find_all(scene, "Brick");
		REQUIRE(bricks.size() == 2);
		for (Entity brick : bricks) {
			CHECK(brick.get_component<MaterialComponent>().asset == brick_asset);
		}

		Graphics::MaterialData brick;
		REQUIRE(Graphics::load_material_file(brick_asset, brick));
		CHECK(brick.shader == Graphics::STANDARD_SHADER);
		CHECK(brick.double_sided);
		REQUIRE(brick.values.contains("baseColor"));
		CHECK(Math::length(std::get<Vec4>(brick.values.at("baseColor")) - Vec4(1, 0.5F, 0.25F, 1)) < 1e-4F);
		CHECK(std::get<Graphics::TextureReference>(brick.values.at("baseColorMap")).path ==
			  scene_dir() + "/split/textures/brick.png");

		Graphics::MaterialData glass;
		REQUIRE(Graphics::load_material_file(scene_dir() + "/split/shared_Materials/Glass.aqmat", glass));
		CHECK(glass.blend_mode == Graphics::BlendMode::Transparent);
	}

	TEST_CASE("placing a model again keeps the edits made to its materials") {
		test_asset_library();
		remove_test_files("split/edited_Materials");
		const std::string path = scene_dir() + "/split/edited.gltf";
		write_test_file("split/edited.gltf", two_material_gltf());
		Scene scene("Models");
		REQUIRE(instantiate_model(scene, path).is_valid());

		const std::string brick_asset = scene_dir() + "/split/edited_Materials/Brick.aqmat";
		Graphics::MaterialData edited;
		REQUIRE(Graphics::load_material_file(brick_asset, edited));
		edited.values["baseColor"] = Vec4(0.F, 0.F, 1.F, 1.F);
		REQUIRE(Graphics::save_material_file(brick_asset, edited));

		REQUIRE(instantiate_model(scene, path).is_valid());
		Graphics::MaterialData reloaded;
		REQUIRE(Graphics::load_material_file(brick_asset, reloaded));
		CHECK(Math::length(std::get<Vec4>(reloaded.values.at("baseColor")) - Vec4(0, 0, 1, 1)) < 1e-4F);
	}

	TEST_CASE("file materials with the same name get a file each") {
		test_asset_library();
		remove_test_files("split/twins_Materials");
		std::string gltf = two_material_gltf();
		Foundation::replace_all(gltf, R"("name":"Glass")", R"("name":"Brick")");
		const std::string path = scene_dir() + "/split/twins.gltf";
		write_test_file("split/twins.gltf", gltf);
		Scene scene("Models");
		REQUIRE(instantiate_model(scene, path).is_valid());

		std::vector<std::string> assets;
		for (Entity part : find_all(scene, "Brick")) {
			assets.push_back(part.get_component<MaterialComponent>().asset);
		}
		std::ranges::sort(assets);
		REQUIRE(assets.size() == 2);
		CHECK(assets[0] == scene_dir() + "/split/twins_Materials/Brick.aqmat");
		CHECK(assets[1] == scene_dir() + "/split/twins_Materials/Brick_1.aqmat");
	}

	TEST_CASE("a model in a folder that can't be written gives each part its own copy of the material") {
		test_asset_library();
		write_test_file("locked/wall.gltf", two_material_gltf());
		auto *vfs = Platform::Filesystem::VirtualFileSystem::get();
		REQUIRE(vfs->mount("/mesh-tests-locked",
						   std::make_shared<Platform::Filesystem::NativeFileSystem>(
							   (std::filesystem::temp_directory_path() / "aquila-mesh-tests" / "locked").string()),
						   0, true));
		Scene scene("Models");
		REQUIRE(instantiate_model(scene, "/mesh-tests-locked/wall.gltf").is_valid());
		vfs->unmount("/mesh-tests-locked");

		Entity brick = find(scene, "Brick");
		REQUIRE(brick.is_valid());
		const auto &material = brick.get_component<MaterialComponent>();
		CHECK(material.asset.empty());
		REQUIRE(material.embedded.values.contains("baseColor"));
		CHECK(Math::length(std::get<Vec4>(material.embedded.values.at("baseColor")) - Vec4(1, 0.5F, 0.25F, 1)) < 1e-4F);
		CHECK(find(scene, "Glass").get_component<MaterialComponent>().embedded.blend_mode ==
			  Graphics::BlendMode::Transparent);
	}

	TEST_CASE("a placed model goes under the parent it's given") {
		test_asset_library();
		const std::string path = scene_dir() + "/split/child.gltf";
		write_test_file("split/child.gltf", quad_gltf(K_QUAD_DATA_URI, K_NODES));
		Scene scene("Models");
		const Entity parent = scene.get_entity_manager()->create_entity("Shelf");
		const Entity root = instantiate_model(scene, path, parent);
		REQUIRE(root.is_valid());
		CHECK(root.get_component<SceneNodeComponent>().parent == parent);
	}

	TEST_CASE("a mirrored node still faces the right way once placed") {
		test_asset_library();
		const std::string path = scene_dir() + "/split/placed_mirrored.gltf";
		write_test_file("split/placed_mirrored.gltf", quad_gltf(K_QUAD_DATA_URI, K_MIRRORED_NODES));
		Scene scene("Models");
		REQUIRE(instantiate_model(scene, path).is_valid());
		scene.update_transform_hierarchy();
		for (std::string_view name : { "Plain", "Mirrored" }) {
			CAPTURE(name);
			Entity entity = find(scene, name);
			REQUIRE(entity.is_valid());
			const Vec3 scale = entity.get_component<TransformComponent>().get_local_scale();
			CHECK(scale.x > 0.F);
			CHECK(scale.y > 0.F);
			CHECK(scale.z > 0.F);
			const auto &mesh = entity.get_component<MeshComponent>();
			REQUIRE(mesh.is_valid());
			const MeshData world =
				in_world(*mesh.mesh.get(), entity.get_component<TransformComponent>().get_world_matrix());
			CHECK(count_inside_out_triangles(world) == 0);
			CHECK(Math::length(center_of(world) - (name == "Plain" ? Vec3(0.F) : Vec3(-5, 0, 0))) < 1e-4F);
		}
	}

	TEST_CASE("a file that doesn't import places nothing") {
		test_asset_library();
		Scene scene("Models");
		CHECK_FALSE(instantiate_model(scene, scene_dir() + "/split/missing.gltf").is_valid());
		CHECK(scene.get_registry().view<MetadataComponent>().empty());
	}
}

TEST_SUITE("Mesh assets") {
	TEST_CASE("equal sources share one mesh, defaults included") {
		AssetLibrary &library = test_asset_library();
		const Ref<Mesh> a = library.load_now<Mesh>(MeshSource::procedural("sphere").to_key()).get();
		const Ref<Mesh> b =
			library.load_now<Mesh>(MeshSource::procedural("sphere", { { "radius", 0.5F } }).to_key()).get();
		const Ref<Mesh> c =
			library.load_now<Mesh>(MeshSource::procedural("sphere", { { "radius", 1.F } }).to_key()).get();
		REQUIRE(a != nullptr);
		CHECK(a == b);
		CHECK(a != c);
		CHECK(a->get_source().params.size() == 3);
	}

	TEST_CASE("a mesh stays loaded until the library is cleared") {
		AssetLibrary &library = test_asset_library();
		const std::weak_ptr<Mesh> weak =
			library.load_now<Mesh>(MeshSource::procedural("cylinder", { { "height", 3.F } }).to_key()).get();
		CHECK_FALSE(weak.expired());
		library.clear();
		CHECK(weak.expired());
	}

	TEST_CASE("nothing to load gives no mesh") {
		AssetLibrary &library = test_asset_library();
		CHECK(library.load_now<Mesh>(MeshSource{}.to_key()).is_empty());
		CHECK(library.load_now<Mesh>(MeshSource::procedural("teapot").to_key()).has_failed());
		scene_dir();
		CHECK(library.load_now<Mesh>(MeshSource::asset("/mesh-tests/missing.glb").to_key()).has_failed());
		CHECK(library.load_now<Mesh>(MeshSource::asset("/mesh-tests/missing.glb", 0).to_key()).has_failed());
	}

	TEST_CASE("parts of a model share one import") {
		const std::string path = scene_dir() + "/split/library.gltf";
		write_test_file("split/library.gltf", two_material_gltf());
		AssetLibrary &library = test_asset_library();
		const Ref<Mesh> first = library.load_now<Mesh>(MeshSource::asset(path, 0).to_key()).get();
		const Ref<Mesh> second = library.load_now<Mesh>(MeshSource::asset(path, 1).to_key()).get();
		REQUIRE(first != nullptr);
		REQUIRE(second != nullptr);
		CHECK(first != second);
		CHECK(first->get_source() == MeshSource::asset(path, 0));
		CHECK(library.load_now<Mesh>(MeshSource::asset(path, 0).to_key()).get() == first);
		CHECK(library.load_now<Mesh>(MeshSource::asset(path, 2).to_key()).has_failed());
		CHECK(library.load_now<Model>(Graphics::model_key(path)) == library.load_now<Model>(Graphics::model_key(path)));

		const Ref<Mesh> merged = library.load_now<Mesh>(MeshSource::asset(path).to_key()).get();
		REQUIRE(merged != nullptr);
		CHECK(merged != first);
		CHECK(merged->get_primitives().size() == 2);
	}

	TEST_CASE("a mesh source survives the round trip through its key") {
		const MeshSource sphere = MeshSource::procedural("sphere", { { "radius", 0.25F } });
		test_asset_library();
		const Option<MeshSource> back = MeshSource::from_key(sphere.to_key());
		REQUIRE(back.has_value());
		CHECK(back->generator == "sphere");
		CHECK(back->params.at("radius") == doctest::Approx(0.25F));
		CHECK(back->params.size() == 3);
		CHECK(MeshSource::from_key(MeshSource::asset("/a.glb", 3).to_key()) == MeshSource::asset("/a.glb", 3));
		CHECK(MeshSource::from_key(MeshSource::asset("/a.glb").to_key()) == MeshSource::asset("/a.glb"));
		CHECK_FALSE(MeshSource::from_key(Graphics::model_key("/a.glb")).has_value());
	}
}

TEST_SUITE("Scene serialization") {
	TEST_CASE("rotations survive a save and a load, old files with only x, y, z load right") {
		test_asset_library();
		auto same_rotation = [](const Quaternion &a, const Quaternion &b) {
			return std::abs(std::abs(glm::dot(a, b)) - 1.F) < 1e-5F;
		};
		const Quaternion turned = Quaternion(Math::radians(Vec3(30.F, 135.F, -20.F)));
		const std::string path = scene_dir() + "/rotation.aqscene";
		{
			Scene scene("Saved");
			Entity thing = scene.get_entity_manager()->create_entity("Thing");
			thing.get_component<TransformComponent>().set_local_rotation(turned);
			REQUIRE(scene.serialize(path));
		}
		Scene loaded("Loaded");
		REQUIRE(loaded.deserialize(path));
		AssetLibrary::get()->finish_loading();
		CHECK(same_rotation(find(loaded, "Thing").get_component<TransformComponent>().get_local_rotation(), turned));

		const Quaternion legacy = Quaternion(Math::radians(Vec3(0.F, 120.F, 0.F)));
		const std::string old_path = scene_dir() + "/old_rotation.aqscene";
		std::ofstream(std::filesystem::temp_directory_path() / "aquila-mesh-tests" / "old_rotation.aqscene")
			<< "{ \"scene_name\": \"Old\", \"entities\": { \"0\": { \"components\": {"
			   " \"metadata_component\": { \"name\": \"Thing\", \"uuid\": \""
			<< Foundation::UUID::generate().to_string()
			<< "\" }, \"transform_component\": { \"position\": [0, 0, 0], \"rotation\": [" << legacy.x << ", "
			<< legacy.y << ", " << legacy.z << "], \"scale\": [1, 1, 1] } } } } }";
		Scene old("Old");
		REQUIRE(old.deserialize(old_path));
		CHECK(same_rotation(find(old, "Thing").get_component<TransformComponent>().get_local_rotation(), legacy));
	}

	TEST_CASE("lights and cameras save in physical units, old light values get scaled to look the same at EV 15") {
		test_asset_library();
		const std::string path = scene_dir() + "/lights.aqscene";
		{
			Scene scene("Saved");
			Entity sun = scene.get_entity_manager()->create_entity("Sun");
			sun.add_component<LightComponent>(LightComponent::Type::Directional, Vec3(1.F), 50000.F);
			Entity eye = scene.get_entity_manager()->create_entity("Eye");
			eye.add_component<CameraComponent>().ev100 = 9.F;
			REQUIRE(scene.serialize(path));
		}
		Scene loaded("Loaded");
		REQUIRE(loaded.deserialize(path));
		AssetLibrary::get()->finish_loading();
		CHECK(find(loaded, "Sun").get_component<LightComponent>().get_intensity() == doctest::Approx(50000.F));
		CHECK(find(loaded, "Eye").get_component<CameraComponent>().ev100 == doctest::Approx(9.F));

		const std::string old_path = scene_dir() + "/old_lights.aqscene";
		std::ofstream(std::filesystem::temp_directory_path() / "aquila-mesh-tests" / "old_lights.aqscene")
			<< "{ \"scene_name\": \"Old\", \"entities\": {"
			   " \"0\": { \"components\": { \"metadata_component\": { \"name\": \"Sun\", \"uuid\": \""
			<< Foundation::UUID::generate().to_string()
			<< "\" }, \"light_component\": { \"type\": 1, \"intensity\": 1 } } },"
			   " \"1\": { \"components\": { \"metadata_component\": { \"name\": \"Bulb\", \"uuid\": \""
			<< Foundation::UUID::generate().to_string()
			<< "\" }, \"light_component\": { \"type\": 0, \"intensity\": 1 } } } } }";
		Scene old("Old");
		REQUIRE(old.deserialize(old_path));
		const F32 scale = 1.2F * std::exp2(15.F);
		CHECK(find(old, "Sun").get_component<LightComponent>().get_intensity() == doctest::Approx(scale));
		CHECK(find(old, "Bulb").get_component<LightComponent>().get_intensity() ==
			  doctest::Approx(scale * 4.F * Math::PI));
	}

	TEST_CASE("script field overrides and entity references survive a save, a load and a copy") {
		test_asset_library();
		register_script_component();
		const std::string path = scene_dir() + "/script_fields.aqscene";
		Foundation::UUID target_id;
		{
			Scene scene("Saved");
			Entity target = scene.get_entity_manager()->create_entity("Target");
			target_id = target.get_component<MetadataComponent>().get_id();
			Entity scripted = scene.get_entity_manager()->create_entity("Scripted");
			auto &script =
				scripted.add_component<ScriptComponent>(ScriptComponent{ .path = "/project/Content/a.luau" });
			script.fields["speed"] = 7.5;
			script.fields["alive"] = false;
			script.fields["label"] = std::string("boss");
			script.fields["offset"] = Vec3(1.F, 2.F, 3.F);
			script.fields["target"] = EntityReference{ target_id };
			REQUIRE(scene.serialize(path));
		}

		Scene loaded("Loaded");
		REQUIRE(loaded.deserialize(path));
		AssetLibrary::get()->finish_loading();
		Scene copy;
		copy.copy_from(loaded);
		for (Scene *scene : { &loaded, &copy }) {
			Entity scripted = find(*scene, "Scripted");
			REQUIRE(scripted.is_valid());
			const auto &script = scripted.get_component<ScriptComponent>();
			CHECK(script.path == "/project/Content/a.luau");
			REQUIRE(script.fields.size() == 5);
			CHECK(std::get<F64>(script.fields.at("speed")) == doctest::Approx(7.5));
			CHECK_FALSE(std::get<bool>(script.fields.at("alive")));
			CHECK(std::get<std::string>(script.fields.at("label")) == "boss");
			CHECK(std::get<Vec3>(script.fields.at("offset")) == Vec3(1.F, 2.F, 3.F));
			CHECK(std::get<EntityReference>(script.fields.at("target")).id == target_id);
			CHECK(find(*scene, "Target").get_component<MetadataComponent>().get_id() == target_id);
		}
	}

	TEST_CASE("a scene saves the mesh source and loads it back") {
		test_asset_library();
		const std::string path = scene_dir() + "/round_trip.aqscene";
		{
			Scene scene("Saved");
			Entity ball = scene.get_entity_manager()->create_entity("Ball");
			auto &mesh = ball.add_component<MeshComponent>();
			mesh.set_mesh(
				AssetLibrary::get()->load<Mesh>(MeshSource::procedural("sphere", { { "segments", 8.F } }).to_key()));
			mesh.receive_shadows = false;
			Entity empty = scene.get_entity_manager()->create_entity("Empty");
			empty.add_component<MeshComponent>();
			REQUIRE(scene.serialize(path));
		}

		Scene loaded("Loaded");
		REQUIRE(loaded.deserialize(path));
		AssetLibrary::get()->finish_loading();
		Entity ball = find(loaded, "Ball");
		REQUIRE(ball.is_valid());
		const auto &mesh = ball.get_component<MeshComponent>();
		REQUIRE(mesh.is_valid());
		CHECK(mesh.get_source().generator == "sphere");
		CHECK(mesh.get_source().params.at("segments") == doctest::Approx(8.F));
		CHECK_FALSE(mesh.receive_shadows);

		Entity empty = find(loaded, "Empty");
		REQUIRE(empty.is_valid());
		CHECK(empty.has_component<MeshComponent>());
		CHECK_FALSE(empty.get_component<MeshComponent>().is_valid());
	}

	TEST_CASE("a placed model saves its parts and loads them back, whole-file meshes stay whole") {
		test_asset_library();
		const std::string model_path = scene_dir() + "/split/saved.gltf";
		write_test_file("split/saved.gltf", quad_gltf(K_QUAD_DATA_URI, K_NODES));
		const std::string path = scene_dir() + "/model.aqscene";
		{
			Scene scene("Saved");
			REQUIRE(instantiate_model(scene, model_path).is_valid());
			Entity whole = scene.get_entity_manager()->create_entity("Whole");
			whole.add_component<MeshComponent>().set_mesh(
				AssetLibrary::get()->load<Mesh>(MeshSource::asset(model_path).to_key()));
			REQUIRE(scene.serialize(path));
		}

		Scene loaded("Loaded");
		REQUIRE(loaded.deserialize(path));
		AssetLibrary::get()->finish_loading();
		Entity root = find(loaded, "saved");
		REQUIRE(root.is_valid());
		REQUIRE(root.has_component<UnpackedModelComponent>());
		CHECK(root.get_component<UnpackedModelComponent>().path == model_path);
		Entity right = find(loaded, "Right");
		REQUIRE(right.is_valid());
		CHECK(right.get_component<SceneNodeComponent>().parent == root);
		REQUIRE(right.get_component<MeshComponent>().is_valid());
		CHECK(right.get_component<MeshComponent>().get_source() == MeshSource::asset(model_path, 0));

		Entity whole = find(loaded, "Whole");
		REQUIRE(whole.is_valid());
		REQUIRE(whole.get_component<MeshComponent>().is_valid());
		CHECK_FALSE(whole.get_component<MeshComponent>().get_source().mesh_index.has_value());
		CHECK(whole.get_component<MeshComponent>().mesh.get()->get_primitives().size() == 2);
	}

	TEST_CASE("scenes saved in the old PascalCase format still load") {
		test_asset_library();
		const std::string path = scene_dir() + "/legacy.aqscene";
		REQUIRE(Platform::Filesystem::VirtualFileSystem::get()->write_text_file(path, R"({
			"SceneName": "Old",
			"Entities": {
				"0": {
					"MetadataComponent": { "Name": "Box", "UUID": "11095055-b2be-45ed-a1d9-3e0b596ae123",
										   "Enabled": true, "Selected": false },
					"TransformComponent": { "Position": [1.0, 2.0, 3.0], "Rotation": [0.0, 0.0, 0.0],
											"Scale": [1.0, 1.0, 1.0] },
					"SceneNodeComponent": { "Parent": "null", "Children": [] },
					"MeshComponent": { "Path": "procedural://cube/0.5", "DebugName": "Box", "CastShadows": false }
				}
			}
		})"));

		Scene scene("Loaded");
		REQUIRE(scene.deserialize(path));
		AssetLibrary::get()->finish_loading();
		CHECK(scene.get_scene_name() == "Old");
		Entity box = find(scene, "Box");
		REQUIRE(box.is_valid());
		const auto &mesh = box.get_component<MeshComponent>();
		REQUIRE(mesh.is_valid());
		CHECK(mesh.get_source().generator == "cube");
		CHECK(mesh.get_source().params.at("size") == doctest::Approx(1.F));
		CHECK_FALSE(mesh.cast_shadows);
	}

	TEST_CASE("broken scene files are rejected") {
		test_asset_library();
		const std::string path = scene_dir() + "/broken.aqscene";
		REQUIRE(Platform::Filesystem::VirtualFileSystem::get()->write_text_file(path, "{ not json"));
		Scene scene("Loaded");
		CHECK_FALSE(scene.deserialize(path));
	}

	TEST_CASE("ids, visibility, materials and the primary camera survive a round trip") {
		test_asset_library();
		const std::string path = scene_dir() + "/identity.aqscene";
		std::string box_id;
		{
			Scene scene("Saved");
			Entity box = scene.get_entity_manager()->create_entity("Box");
			box_id = box.get_component<MetadataComponent>().get_id().to_string();
			box.get_component<MetadataComponent>().set_visible(false);
			auto &material = box.add_component<MaterialComponent>();
			material.embedded.shader = "Custom/Toon.slang";
			material.embedded.values["roughness"] = 0.25F;
			Entity shared = scene.get_entity_manager()->create_entity("Shared");
			shared.add_component<MaterialComponent>().asset = "/project/Content/Brick.aqmat";
			Entity camera = scene.get_entity_manager()->create_entity("Camera");
			camera.add_component<CameraComponent>().primary = true;
			REQUIRE(scene.serialize(path));
		}

		Scene loaded("Loaded");
		bool notified = false;
		loaded.on_loaded.connect([&notified] { notified = true; });
		REQUIRE(loaded.deserialize(path));
		AssetLibrary::get()->finish_loading();
		CHECK(notified);

		Entity box = find(loaded, "Box");
		REQUIRE(box.is_valid());
		CHECK(box.get_component<MetadataComponent>().get_id().to_string() == box_id);
		CHECK_FALSE(box.get_component<MetadataComponent>().is_visible());
		const auto &material = box.get_component<MaterialComponent>();
		CHECK(material.material == nullptr);
		CHECK_FALSE(material.uses_asset());
		CHECK(material.embedded.shader == "Custom/Toon.slang");
		REQUIRE(material.embedded.values.contains("roughness"));
		CHECK(std::get<F32>(material.embedded.values.at("roughness")) == doctest::Approx(0.25F));
		CHECK(find(loaded, "Shared").get_component<MaterialComponent>().asset == "/project/Content/Brick.aqmat");

		REQUIRE(loaded.has_active_camera());
		CHECK(loaded.get_active_camera_entity().get_component<MetadataComponent>().get_name() == "Camera");
	}

	TEST_CASE("loading twice keeps the entity names") {
		test_asset_library();
		const std::string path = scene_dir() + "/names.aqscene";
		{
			Scene scene("Saved");
			scene.get_entity_manager()->create_entity("Lamp");
			REQUIRE(scene.serialize(path));
		}
		Scene loaded("Loaded");
		REQUIRE(loaded.deserialize(path));
		AssetLibrary::get()->finish_loading();
		REQUIRE(loaded.deserialize(path));
		AssetLibrary::get()->finish_loading();
		CHECK(find(loaded, "Lamp").is_valid());
		CHECK(loaded.get_registry().view<MetadataComponent>().size() == 1);
	}
}
