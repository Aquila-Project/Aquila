#include "Aquila/Scene/SceneStatistics.h"

#include "Aquila/Graphics/Resources/Mesh.h"
#include "Aquila/Scene/Components/LightComponent.h"
#include "Aquila/Scene/Components/MeshComponent.h"
#include "Aquila/Scene/Components/MetadataComponent.h"
#include "Aquila/Scene/Components/ModelComponent.h"
#include "Aquila/Scene/Scene.h"

namespace Aquila::SceneManagement {

using namespace Aquila::SceneManagement::Components;

namespace {

GeometryStatistics geometry_of(const Graphics::Resources::Mesh &mesh) {
	const Uint32 corners = mesh.has_index_buffer() ? mesh.get_index_count() : mesh.get_vertex_count();
	return { .vertices = mesh.get_surface().positions, .triangles = corners / 3 };
}

void add(GeometryStatistics &into, const GeometryStatistics &counts) {
	into.vertices += counts.vertices;
	into.triangles += counts.triangles;
}

} // namespace

SceneStatistics StatisticsCollector::collect(Scene &scene, Entity selected) {
	SceneStatistics statistics;
	auto &registry = scene.get_registry();

	statistics.objects = static_cast<Uint32>(registry.view<MetadataComponent>().size());
	statistics.lights = static_cast<Uint32>(registry.view<LightComponent>().size());

	const bool has_selection = selected.is_valid() && selected.exists();
	statistics.selected_objects = has_selection ? 1U : 0U;

	for (auto [handle, mesh_component] : registry.view<MeshComponent>().each()) {
		if (!mesh_component.is_valid()) {
			continue;
		}
		++statistics.meshes;

		const GeometryStatistics counts = geometry_of(*mesh_component.mesh.get());
		add(statistics.total, counts);
		if (has_selection && handle == selected.get_handle()) {
			add(statistics.selected, counts);
		}
	}

	for (auto [handle, model_component] : registry.view<ModelComponent>().each()) {
		const Ref<Graphics::Resources::Model> model = model_component.model.get();
		if (!model || !Assets::AssetLibrary::get()->is_complete(model_component.model.get_key())) {
			continue;
		}
		const bool is_selected = has_selection && handle == selected.get_handle();
		for (const Graphics::Resources::ModelInstance &instance : model->instances) {
			++statistics.meshes;
			const GeometryStatistics counts = geometry_of(*model->parts[instance.part].mesh);
			add(statistics.total, counts);
			if (is_selected) {
				add(statistics.selected, counts);
			}
		}
	}

	return statistics;
}

} // namespace Aquila::SceneManagement
