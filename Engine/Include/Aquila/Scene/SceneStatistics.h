#ifndef AQUILA_SCENE_SCENE_STATISTICS_H
#define AQUILA_SCENE_SCENE_STATISTICS_H

#include "Aquila/Foundation/PrimitiveTypes.h"
#include "Aquila/Scene/Entity.h"

namespace Aquila::Graphics::Resources {
class Mesh;
}

namespace Aquila::SceneManagement {

class Scene;

struct GeometryStatistics {
	Uint64 vertices = 0;
	Uint64 triangles = 0;
};

struct SceneStatistics {
	Uint32 objects = 0;
	Uint32 meshes = 0;
	Uint32 lights = 0;
	GeometryStatistics total;

	Uint32 selected_objects = 0;
	GeometryStatistics selected;
};

class StatisticsCollector {
  public:
	/// Vertices are MeshSurface::positions, measured when the mesh was made, so this is cheap every frame.
	[[nodiscard]] SceneStatistics collect(Scene &scene, Entity selected);
};

} // namespace Aquila::SceneManagement

#endif
