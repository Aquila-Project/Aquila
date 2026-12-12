#include "Aquila/Graphics/Resources/Model/Model.h"

namespace Aquila::Graphics::Resources {

std::vector<ModelInstance> compute_model_instances(const Model &model) {
	std::vector<ModelInstance> instances;
	std::vector<Mat4> world(model.nodes.size(), Mat4(1.F));
	for (Usize i = 0; i < model.nodes.size(); ++i) {
		const ModelNode &node = model.nodes[i];
		const Mat4 local =
			glm::translate(Mat4(1.F), node.position) * glm::toMat4(node.rotation) * glm::scale(Mat4(1.F), node.scale);
		world[i] = world[i] * local;
		for (Uint32 child : node.children) {
			if (child < world.size()) {
				world[child] = world[i];
			}
		}
		for (Uint32 part : node.meshes) {
			if (part < model.parts.size()) {
				instances.push_back({ .part = part, .transform = world[i] });
			}
		}
	}
	return instances;
}

}
