#ifndef AQUILA_GRAPHICS_RESOURCES_MODEL_H
#define AQUILA_GRAPHICS_RESOURCES_MODEL_H

#include "Aquila/Graphics/Resources/Model/ModelInstance.h"
#include "Aquila/Graphics/Resources/Model/ModelMaterial.h"
#include "Aquila/Graphics/Resources/Model/ModelNode.h"
#include "Aquila/Graphics/Resources/Model/ModelPart.h"

namespace Aquila::Graphics::Resources {

/// A model file split into its parts. `nodes[0]` is the root. Nodes with no part anywhere below them are left out,
/// the root is always there.
///
/// A mesh used by several nodes is one part, unless some of those nodes are mirrored (negative determinant): the
/// mirrored ones share a second, mirrored copy, so the nodes themselves keep a positive scale and nothing renders
/// inside out.
struct Model {
	/// VFS path of the file.
	std::string path;
	std::vector<ModelNode> nodes;
	std::vector<ModelPart> parts;
	std::vector<ModelMaterial> materials;
	/// Every part as the file places it, from compute_model_instances().
	std::vector<ModelInstance> instances;
};

/// Walks the node tree once: one instance per node and part, with the node's matrix composed from the root.
[[nodiscard]] std::vector<ModelInstance> compute_model_instances(const Model &model);

}

#endif
