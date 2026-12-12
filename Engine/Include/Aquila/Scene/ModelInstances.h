#ifndef AQUILA_SCENE_MODEL_INSTANCES_H
#define AQUILA_SCENE_MODEL_INSTANCES_H

#include "Aquila/Scene/Entity.h"

namespace Aquila::SceneManagement {

class Scene;

/// Places a model file in `scene` as entities: the root node becomes an entity named after the file with an
/// UnpackedModelComponent, every other node an entity named and placed like in the file. A node with one part gets its
/// MeshComponent and MaterialComponent itself, a node with several gets a child per part, named after the part's
/// material. Every material of the file is written once to `<model folder>/<model name>_Materials/<material>.aqmat`
/// (standard Lit shader) and the parts that use it share that asset. A file that's already there is kept, so edits
/// survive placing the model again. Where the folder can't be written, each part gets its own copy instead (logged).
/// Blocks while the model loads: quick when it is already loaded or in the Imported folder. Main thread only.
/// @return the root, a null Entity when the file doesn't import (logged, nothing is created)
Entity instantiate_model(Scene &scene, const std::string &path, Entity parent = {});

/// Places a model file in `scene` as one entity named after the file, with a ModelComponent that draws the whole
/// model once it has loaded. Never blocks: the model loads in the background. Main thread only.
Entity place_model(Scene &scene, const std::string &path, Entity parent = {});

}

#endif
