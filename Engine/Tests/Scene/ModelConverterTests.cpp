#include <doctest.h>

#include "Aquila/Foundation/Math/Math.h"
#include "Aquila/Foundation/SharedConstants.h"
#include "Aquila/Graphics/Material/MaterialData.h"
#include "Aquila/Graphics/Resources/FlattenModel.h"
#include "Aquila/Graphics/Resources/LitMaterialMapping.h"
#include "Aquila/Graphics/Resources/ModelConverter.h"
#include "Aquila/Graphics/Resources/ModelFile/ModelFile.h"

using namespace Aquila;
using namespace Aquila::Graphics;
using namespace Aquila::Graphics::Resources;

namespace {

std::string texture_of(const MaterialData &data, const std::string &name) {
	return std::get<TextureReference>(data.values.at(name)).path;
}

F32 float_of(const MaterialData &data, const std::string &name) {
	return std::get<F32>(data.values.at(name));
}

std::string model_path() {
	return "/models/test.gltf";
}

ModelFileMesh triangle() {
	ModelFileMesh mesh;
	mesh.name = "Triangle";
	mesh.positions = { Vec3(0.F, 0.F, 0.F), Vec3(1.F, 0.F, 0.F), Vec3(0.F, 1.F, 0.F) };
	mesh.normals = { Vec3(0.F, 0.F, 1.F), Vec3(0.F, 0.F, 1.F), Vec3(0.F, 0.F, 1.F) };
	mesh.uvs = { Vec2(0.25F, 0.25F), Vec2(1.F, 0.F), Vec2(0.F, 1.F) };
	mesh.indices = { 0, 1, 2 };
	return mesh;
}

ModelFileMesh quad(bool with_tangents) {
	ModelFileMesh mesh;
	mesh.name = "Quad";
	mesh.positions = { Vec3(-1.F, -1.F, 0.F), Vec3(1.F, -1.F, 0.F), Vec3(1.F, 1.F, 0.F), Vec3(-1.F, 1.F, 0.F) };
	mesh.normals.assign(4, Vec3(0.F, 0.F, 1.F));
	mesh.uvs = { Vec2(0.F, 0.F), Vec2(1.F, 0.F), Vec2(1.F, 1.F), Vec2(0.F, 1.F) };
	if (with_tangents) {
		mesh.tangents.assign(4, Vec4(1.F, 0.F, 0.F, 1.F));
	}
	mesh.indices = { 0, 1, 2, 0, 2, 3 };
	return mesh;
}

ModelFileNode node(Mat4 transform, std::vector<Uint32> meshes, std::vector<Uint32> children = {}) {
	return { .name = "Node", .transform = transform, .meshes = std::move(meshes), .children = std::move(children) };
}

ModelFile one_mesh(ModelFileMesh mesh) {
	ModelFile file;
	file.meshes.push_back(std::move(mesh));
	file.nodes.push_back(node(Mat4(1.F), { 0 }));
	return file;
}

Model convert(const ModelFile &file) {
	return ModelConverter(file, model_path()).convert();
}

bool is_finite(const Vec3 &v) {
	return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

bool is_finite(const Vec4 &v) {
	return is_finite(Vec3(v)) && std::isfinite(v.w);
}

Vec3 primitive_center(const MeshData &data, Usize index) {
	const RHI::GPUMeshPrimitive &primitive = data.primitives[index];
	Vec3 sum(0.F);
	for (Uint32 i = 0; i < primitive.vertex_count; ++i) {
		sum += data.vertices[primitive.first_vertex + i].pos;
	}
	return sum / static_cast<F32>(primitive.vertex_count);
}

ModelFile two_nodes(const Mat4 &second) {
	ModelFile file;
	file.meshes.push_back(triangle());
	file.nodes.push_back(node(Mat4(1.F), {}, { 1, 2 }));
	file.nodes.push_back(node(Mat4(1.F), { 0 }));
	file.nodes.push_back(node(second, { 0 }));
	return file;
}

Mat4 mirror_x() {
	return glm::scale(Mat4(1.F), Vec3(-1.F, 1.F, 1.F));
}

}

TEST_SUITE("Lit material mapping") {
	TEST_CASE("base color, metallic, roughness and every texture map to the Lit parameters") {
		ModelFileMaterial material;
		material.base_color = Vec4(1.F, 0.5F, 0.25F, 1.F);
		material.metallic = 0.25F;
		material.roughness = 0.75F;
		material.double_sided = true;
		material.base_color_texture = "/m/brick.png";
		material.normal_texture = "/m/normal.png";
		material.normal_scale = 0.5F;
		material.metallic_roughness_texture = "/m/mr.png";
		material.occlusion_texture = "/m/ao.png";
		material.occlusion_strength = 0.8F;
		material.emissive_texture = "/m/glow.png";

		const MaterialData data = to_lit_material(material);
		CHECK(data.shader == STANDARD_SHADER);
		CHECK(data.double_sided);
		CHECK(data.blend_mode == BlendMode::Opaque);
		CHECK(std::get<Vec4>(data.values.at("baseColor")) == Vec4(1.F, 0.5F, 0.25F, 1.F));
		CHECK(float_of(data, "metallic") == doctest::Approx(0.25F));
		CHECK(float_of(data, "roughness") == doctest::Approx(0.75F));
		CHECK(texture_of(data, "baseColorMap") == "/m/brick.png");
		CHECK(texture_of(data, "normalMap") == "/m/normal.png");
		CHECK(float_of(data, "normalStrength") == doctest::Approx(0.5F));
		CHECK(texture_of(data, "metallicRoughnessMap") == "/m/mr.png");
		CHECK(texture_of(data, "occlusionMap") == "/m/ao.png");
		CHECK(float_of(data, "occlusionStrength") == doctest::Approx(0.8F));
		CHECK(texture_of(data, "emissiveMap") == "/m/glow.png");
		CHECK_FALSE(data.values.contains("emissiveColor"));
	}

	TEST_CASE("a normal scale or occlusion strength without its texture is dropped") {
		ModelFileMaterial material;
		material.normal_scale = 0.5F;
		material.occlusion_strength = 0.8F;
		const MaterialData data = to_lit_material(material);
		CHECK_FALSE(data.values.contains("normalStrength"));
		CHECK_FALSE(data.values.contains("occlusionStrength"));
	}

	TEST_CASE("alpha modes") {
		ModelFileMaterial material;
		SUBCASE("mask with its cutoff") {
			material.alpha_mode = ModelFileAlphaMode::Mask;
			material.alpha_cutoff = 0.3F;
			const MaterialData data = to_lit_material(material);
			CHECK(data.blend_mode == BlendMode::Masked);
			CHECK(data.alpha_cutoff == doctest::Approx(0.3F));
		}
		SUBCASE("mask without a cutoff keeps the default") {
			material.alpha_mode = ModelFileAlphaMode::Mask;
			const MaterialData data = to_lit_material(material);
			CHECK(data.blend_mode == BlendMode::Masked);
			CHECK(data.alpha_cutoff == doctest::Approx(MaterialData{}.alpha_cutoff));
		}
		SUBCASE("blend") {
			material.alpha_mode = ModelFileAlphaMode::Blend;
			CHECK(to_lit_material(material).blend_mode == BlendMode::Transparent);
		}
		SUBCASE("no mode and a see-through base color") {
			material.base_color = Vec4(1.F, 1.F, 1.F, 0.5F);
			CHECK(to_lit_material(material).blend_mode == BlendMode::Transparent);
		}
		SUBCASE("an opaque mode wins over a see-through base color") {
			material.alpha_mode = ModelFileAlphaMode::Opaque;
			material.base_color = Vec4(1.F, 1.F, 1.F, 0.5F);
			CHECK(to_lit_material(material).blend_mode == BlendMode::Opaque);
		}
	}

	TEST_CASE("emission in nits times the strength, none for black or missing") {
		ModelFileMaterial material;
		SUBCASE("with a strength") {
			material.emissive_color = Vec3(0.F, 1.F, 0.F);
			material.emissive_strength = 2.F;
			const MaterialData data = to_lit_material(material);
			CHECK(std::get<Vec3>(data.values.at("emissiveColor")) == Vec3(0.F, 1.F, 0.F));
			CHECK(float_of(data, "emissiveIntensity") ==
				  doctest::Approx(SharedConstants::IMPORTED_EMISSIVE_NITS * 2.F));
		}
		SUBCASE("without a strength") {
			material.emissive_color = Vec3(0.F, 1.F, 0.F);
			CHECK(float_of(to_lit_material(material), "emissiveIntensity") ==
				  doctest::Approx(SharedConstants::IMPORTED_EMISSIVE_NITS));
		}
		SUBCASE("black") {
			material.emissive_color = Vec3(0.005F, 0.F, 0.F);
			const MaterialData data = to_lit_material(material);
			CHECK_FALSE(data.values.contains("emissiveColor"));
			CHECK_FALSE(data.values.contains("emissiveIntensity"));
		}
		SUBCASE("missing") {
			const MaterialData data = to_lit_material(material);
			CHECK_FALSE(data.values.contains("emissiveColor"));
			CHECK_FALSE(data.values.contains("emissiveIntensity"));
		}
	}
}

TEST_SUITE("Model converter") {
	TEST_CASE("a triangle comes in with X flipped, its winding reversed and V flipped") {
		const Model model = convert(one_mesh(triangle()));
		REQUIRE(model.parts.size() == 1);
		const Mesh &mesh = *model.parts[0].mesh;
		REQUIRE(mesh.get_vertices().size() == 3);
		CHECK(mesh.get_vertices()[0].pos == Vec3(0.F, 0.F, 0.F));
		CHECK(mesh.get_vertices()[1].pos == Vec3(-1.F, 0.F, 0.F));
		CHECK(mesh.get_vertices()[2].pos == Vec3(0.F, 1.F, 0.F));
		CHECK(mesh.get_vertices()[0].texcoord == Vec2(0.25F, 0.75F));
		for (const RHI::Vertex &vertex : mesh.get_vertices()) {
			CHECK(vertex.normals == Vec3(0.F, 0.F, 1.F));
			CHECK(vertex.color == Vec3(1.F));
		}
		CHECK(mesh.get_indices() == std::vector<Uint32>{ 2, 1, 0 });
		CHECK(mesh.get_source() == MeshSource::asset(model_path(), 0));
		CHECK(model.parts[0].name == "Triangle");
		CHECK(model.path == model_path());
		CHECK(model.instances.size() == 1);
	}

	TEST_CASE("a mesh under a mirrored node is a second part and every node keeps a positive scale") {
		ModelFile file;
		file.meshes.push_back(triangle());
		file.nodes.push_back(node(Mat4(1.F), {}, { 1, 2 }));
		file.nodes.push_back(node(Mat4(1.F), { 0 }));
		file.nodes.push_back(node(glm::translate(Mat4(1.F), Vec3(5.F, 0.F, 0.F)) * mirror_x(), { 0 }));
		const Model model = convert(file);

		REQUIRE(model.nodes.size() == 3);
		CHECK(model.parts.size() == 2);
		CHECK(model.nodes[1].meshes[0] != model.nodes[2].meshes[0]);
		for (const ModelNode &each : model.nodes) {
			CHECK(each.scale.x > 0.F);
			CHECK(each.scale.y > 0.F);
			CHECK(each.scale.z > 0.F);
		}
		CHECK(Math::length(model.nodes[2].position - Vec3(-5.F, 0.F, 0.F)) < 1e-5F);

		REQUIRE(model.instances.size() == 2);
		for (const ModelInstance &instance : model.instances) {
			const Mesh &mesh = *model.parts[instance.part].mesh;
			const Mat3 normal_matrix = glm::transpose(glm::inverse(Mat3(instance.transform)));
			const std::vector<Uint32> &indices = mesh.get_indices();
			REQUIRE(indices.size() == 3);
			std::array<Vec3, 3> corners{};
			for (Usize i = 0; i < 3; ++i) {
				corners[i] = Vec3(instance.transform * Vec4(mesh.get_vertices()[indices[i]].pos, 1.F));
			}
			const Vec3 face = Math::cross(corners[1] - corners[0], corners[2] - corners[0]);
			for (Uint32 index : indices) {
				CHECK(Math::dot(normal_matrix * mesh.get_vertices()[index].normals, face) > 0.F);
			}
		}
	}

	TEST_CASE("a node's rotation survives the conversion") {
		ModelFile file = one_mesh(triangle());
		file.nodes[0].children = { 1 };
		file.nodes[0].meshes.clear();
		file.nodes.push_back(node(glm::rotate(Mat4(1.F), glm::radians(90.F), Vec3(0.F, 1.F, 0.F)), { 0 }));
		const Model model = convert(file);
		REQUIRE(model.nodes.size() == 2);
		CHECK(Math::length(model.nodes[1].rotation * Vec3(0.F, 0.F, 1.F) - Vec3(-1.F, 0.F, 0.F)) < 1e-4F);
	}

	TEST_CASE("nodes with no mesh below them are left out, the root stays") {
		SUBCASE("an empty branch") {
			ModelFile file;
			file.meshes.push_back(triangle());
			file.nodes.push_back(node(Mat4(1.F), {}, { 1, 2 }));
			file.nodes.push_back(node(Mat4(1.F), {}, { 3 }));
			file.nodes.push_back(node(Mat4(1.F), { 0 }));
			file.nodes.push_back(node(Mat4(1.F), {}));
			const Model model = convert(file);
			REQUIRE(model.nodes.size() == 2);
			CHECK(model.nodes[0].children == std::vector<Uint32>{ 1 });
			CHECK(model.nodes[1].meshes == std::vector<Uint32>{ 0 });
		}
		SUBCASE("nothing at all") {
			ModelFile file;
			file.meshes.push_back(triangle());
			file.nodes.push_back(node(Mat4(1.F), {}));
			const Model model = convert(file);
			CHECK(model.nodes.size() == 1);
			CHECK(model.parts.empty());
		}
	}

	TEST_CASE("a mesh without a whole triangle becomes no part") {
		ModelFile file = one_mesh(triangle());
		ModelFileMesh line = triangle();
		line.indices = { 0, 1 };
		file.meshes.push_back(line);
		file.nodes[0].children = { 1 };
		file.nodes.push_back(node(Mat4(1.F), { 1 }));
		const Model model = convert(file);
		CHECK(model.parts.size() == 1);
		CHECK(model.nodes.size() == 1);
	}

	TEST_CASE("a mesh no node uses becomes no part") {
		ModelFile file = one_mesh(triangle());
		file.meshes.push_back(triangle());
		CHECK(convert(file).parts.size() == 1);
	}

	TEST_CASE("a mesh's material is kept when the file has it, dropped when the index is out of range") {
		ModelFileMesh mesh = triangle();
		SUBCASE("in range") {
			mesh.material = 0;
			ModelFile file = one_mesh(mesh);
			file.materials.push_back({ .name = "Brick" });
			const Model model = convert(file);
			CHECK(model.parts[0].material == Option<Uint32>(0));
			REQUIRE(model.materials.size() == 1);
			CHECK(model.materials[0].name == "Brick");
		}
		SUBCASE("out of range") {
			mesh.material = 7;
			CHECK_FALSE(convert(one_mesh(mesh)).parts[0].material.has_value());
		}
	}

	TEST_CASE("file tangents and generated ones agree after the flip") {
		bool with_tangents = false;
		SUBCASE("from the file") {
			with_tangents = true;
		}
		SUBCASE("generated") {
			with_tangents = false;
		}
		const Model model = convert(one_mesh(quad(with_tangents)));
		for (const RHI::Vertex &vertex : model.parts[0].mesh->get_vertices()) {
			CHECK(Math::length(vertex.tangent - Vec4(-1.F, 0.F, 0.F, -1.F)) < 1e-5F);
		}
	}

	TEST_CASE("a mesh without normals gets +Y and generated tangents, nothing NaN") {
		ModelFileMesh mesh = triangle();
		mesh.normals.clear();
		const Model model = convert(one_mesh(mesh));
		for (const RHI::Vertex &vertex : model.parts[0].mesh->get_vertices()) {
			CHECK(vertex.normals == Vec3(0.F, 1.F, 0.F));
			CHECK(is_finite(vertex.tangent));
		}
	}

	TEST_CASE("a node scaled to zero stays finite") {
		ModelFile file = one_mesh(triangle());
		file.nodes[0].meshes.clear();
		file.nodes[0].children = { 1 };
		file.nodes.push_back(node(glm::scale(Mat4(1.F), Vec3(0.F, 1.F, 1.F)), { 0 }));
		const Model model = convert(file);
		REQUIRE(model.nodes.size() == 2);
		CHECK(is_finite(model.nodes[1].position));
		CHECK(is_finite(model.nodes[1].scale));
		CHECK(is_finite(Vec4(model.nodes[1].rotation.x, model.nodes[1].rotation.y, model.nodes[1].rotation.z,
							 model.nodes[1].rotation.w)));
		for (const RHI::Vertex &vertex : model.parts[0].mesh->get_vertices()) {
			CHECK(is_finite(vertex.pos));
			CHECK(is_finite(vertex.normals));
		}
	}
}

TEST_SUITE("Flatten model") {
	TEST_CASE("every instance becomes a primitive, moved by its node and the whole mesh centred") {
		const Model model =
			convert(two_nodes(glm::translate(Mat4(1.F), Vec3(2.F, 0.F, 0.F)) * glm::scale(Mat4(1.F), Vec3(2.F))));
		const MeshData data = flatten_model(model);
		REQUIRE(data.primitives.size() == 2);
		CHECK(data.vertices.size() == 6);
		CHECK(data.indices.size() == 6);
		CHECK(data.primitives[1].first_vertex == 3);
		CHECK(data.primitives[1].first_index == 3);
		CHECK(data.indices[3] == 5);
		CHECK(Math::length(primitive_center(data, 1) - primitive_center(data, 0) - Vec3(-7.F / 3.F, 1.F / 3.F, 0.F)) <
			  1e-5F);

		Vec3 min_corner = data.vertices.front().pos;
		Vec3 max_corner = data.vertices.front().pos;
		for (const RHI::Vertex &vertex : data.vertices) {
			min_corner = Math::min(min_corner, vertex.pos);
			max_corner = Math::max(max_corner, vertex.pos);
			CHECK(Math::length(vertex.normals) == doctest::Approx(1.F));
		}
		CHECK(Math::length((min_corner + max_corner) * 0.5F) < 1e-5F);
	}

	TEST_CASE("a mirrored instance is not inside out once flattened") {
		const MeshData data =
			flatten_model(convert(two_nodes(glm::translate(Mat4(1.F), Vec3(5.F, 0.F, 0.F)) * mirror_x())));
		REQUIRE(data.primitives.size() == 2);
		for (Usize i = 0; i + 2 < data.indices.size(); i += 3) {
			const Vec3 a = data.vertices[data.indices[i]].pos;
			const Vec3 b = data.vertices[data.indices[i + 1]].pos;
			const Vec3 c = data.vertices[data.indices[i + 2]].pos;
			CHECK(Math::dot(data.vertices[data.indices[i]].normals, Math::cross(b - a, c - a)) > 0.F);
		}
	}

	TEST_CASE("an instance scaled to zero stays finite") {
		const MeshData data = flatten_model(convert(two_nodes(glm::scale(Mat4(1.F), Vec3(0.F, 1.F, 1.F)))));
		for (const RHI::Vertex &vertex : data.vertices) {
			CHECK(is_finite(vertex.pos));
			CHECK(is_finite(vertex.normals));
			CHECK(is_finite(vertex.tangent));
		}
	}
}
