#include "Aquila/Graphics/Resources/ModelConverter.h"

#include "Aquila/Foundation/Math/Math.h"
#include "Aquila/Graphics/Resources/LitMaterialMapping.h"
#include "Aquila/Graphics/Resources/MeshTangents.h"

namespace Aquila::Graphics::Resources {

namespace {

Mat4 mirror_x() {
	return glm::scale(Mat4(1.F), Vec3(-1.F, 1.F, 1.F));
}

void set_transform(ModelNode &node, const Mat4 &local) {
	node.position = Vec3(local[3]);
	const std::array<Vec3, 3> axes = { Vec3(local[0]), Vec3(local[1]), Vec3(local[2]) };
	node.scale = Vec3(Math::length(axes[0]), Math::length(axes[1]), Math::length(axes[2]));
	if (node.scale.x <= 0.F || node.scale.y <= 0.F || node.scale.z <= 0.F) {
		node.rotation = Quaternion(1.F, 0.F, 0.F, 0.F);
		return;
	}
	node.rotation =
		glm::normalize(glm::quat_cast(Mat3(axes[0] / node.scale.x, axes[1] / node.scale.y, axes[2] / node.scale.z)));
}

MeshData to_mesh_data(const ModelFileMesh &mesh, bool mirrored) {
	const auto to_engine = [mirrored](const Vec3 &v) { return mirrored ? v : Vec3(-v.x, v.y, v.z); };
	const Usize count = mesh.positions.size();
	const bool has_normals = mesh.normals.size() == count;
	const bool has_uvs = mesh.uvs.size() == count;
	const bool has_tangents = has_normals && mesh.tangents.size() == count;

	MeshData data;
	data.vertices.reserve(count);
	for (Usize i = 0; i < count; ++i) {
		RHI::Vertex vertex{};
		vertex.pos = to_engine(mesh.positions[i]);
		vertex.color = Vec3(1.F);
		vertex.normals = has_normals ? Math::normalize(to_engine(mesh.normals[i])) : Vec3(0.F, 1.F, 0.F);
		if (has_uvs) {
			vertex.texcoord = Vec2(mesh.uvs[i].x, 1.F - mesh.uvs[i].y);
		}
		if (has_tangents) {
			const Vec3 file_tangent = Vec3(mesh.tangents[i]);
			const Vec3 file_bitangent = Math::cross(mesh.normals[i], file_tangent) * mesh.tangents[i].w;
			const Vec3 tangent = Math::normalize(to_engine(file_tangent));
			const Vec3 bitangent = Math::normalize(to_engine(file_bitangent));
			vertex.tangent =
				Vec4(tangent, Math::dot(Math::cross(vertex.normals, tangent), bitangent) < 0.F ? -1.F : 1.F);
		} else {
			vertex.tangent = Vec4(1.F, 0.F, 0.F, -1.F);
		}
		data.vertices.push_back(vertex);
	}

	data.indices.reserve(mesh.indices.size());
	for (Usize i = 0; i + 2 < mesh.indices.size(); i += 3) {
		const std::array<Uint32, 3> corners = { mesh.indices[i], mesh.indices[i + 1], mesh.indices[i + 2] };
		if (std::ranges::any_of(corners, [count](Uint32 corner) { return corner >= count; })) {
			continue;
		}
		if (mirrored) {
			data.indices.insert(data.indices.end(), corners.begin(), corners.end());
		} else {
			data.indices.insert(data.indices.end(), corners.rbegin(), corners.rend());
		}
	}
	if (!has_tangents) {
		generate_tangents(data, 0, 0);
	}

	data.primitives.push_back({
		.first_index = 0,
		.first_vertex = 0,
		.index_count = static_cast<Uint32>(data.indices.size()),
		.vertex_count = static_cast<Uint32>(count),
	});
	return data;
}

}

ModelConverter::ModelConverter(const ModelFile &file, std::string path) : m_file(file) {
	m_model.path = std::move(path);
}

Model ModelConverter::convert() {
	for (const ModelFileMaterial &material : m_file.materials) {
		m_model.materials.push_back({ .name = material.name, .data = to_lit_material(material) });
	}
	if (m_file.nodes.empty()) {
		m_model.nodes.emplace_back();
	} else {
		add_node(0, Mat4(1.F), false, 0);
	}
	m_model.instances = compute_model_instances(m_model);
	return std::move(m_model);
}

Uint32 ModelConverter::add_node(Uint32 index, const Mat4 &parent_world, bool parent_mirrored, Usize depth) {
	const ModelFileNode &node = m_file.nodes[index];
	const Mat4 world = parent_world * node.transform;
	const bool mirrored = glm::determinant(world) < 0.F;
	const Mat4 local =
		(parent_mirrored ? Mat4(1.F) : mirror_x()) * node.transform * (mirrored ? Mat4(1.F) : mirror_x());

	const auto added = static_cast<Uint32>(m_model.nodes.size());
	ModelNode &model_node = m_model.nodes.emplace_back();
	model_node.name = node.name;
	set_transform(model_node, local);

	for (Uint32 mesh : node.meshes) {
		if (is_drawable(mesh)) {
			const Uint32 part = add_part(mesh, mirrored);
			m_model.nodes[added].meshes.push_back(part);
		}
	}
	for (Uint32 child : node.children) {
		if (has_meshes(child, depth + 1)) {
			const Uint32 child_node = add_node(child, world, mirrored, depth + 1);
			m_model.nodes[added].children.push_back(child_node);
		}
	}
	return added;
}

Uint32 ModelConverter::add_part(Uint32 index, bool mirrored) {
	const auto [it, inserted] = m_parts.try_emplace({ index, mirrored }, static_cast<Uint32>(m_model.parts.size()));
	if (!inserted) {
		return it->second;
	}
	const ModelFileMesh &mesh = m_file.meshes[index];
	MeshSource source = MeshSource::asset(m_model.path, it->second);
	auto part_mesh = std::make_unique<Mesh>(source.describe());
	part_mesh->set_data(to_mesh_data(mesh, mirrored), std::move(source));
	const bool has_material = mesh.material && *mesh.material < m_file.materials.size();
	m_model.parts.push_back({
		.name = mesh.name,
		.material = has_material ? mesh.material : std::nullopt,
		.mesh = std::move(part_mesh),
	});
	return it->second;
}

bool ModelConverter::has_meshes(Uint32 index, Usize depth) const {
	if (index >= m_file.nodes.size() || depth > m_file.nodes.size()) {
		return false;
	}
	const ModelFileNode &node = m_file.nodes[index];
	if (std::ranges::any_of(node.meshes, [this](Uint32 mesh) { return is_drawable(mesh); })) {
		return true;
	}
	return std::ranges::any_of(node.children, [this, depth](Uint32 child) { return has_meshes(child, depth + 1); });
}

bool ModelConverter::is_drawable(Uint32 mesh) const {
	if (mesh >= m_file.meshes.size()) {
		return false;
	}
	const ModelFileMesh &file_mesh = m_file.meshes[mesh];
	const Usize count = file_mesh.positions.size();
	for (Usize i = 0; i + 2 < file_mesh.indices.size(); i += 3) {
		if (file_mesh.indices[i] < count && file_mesh.indices[i + 1] < count && file_mesh.indices[i + 2] < count) {
			return true;
		}
	}
	return false;
}

}
