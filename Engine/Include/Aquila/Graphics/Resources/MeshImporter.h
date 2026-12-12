#ifndef AQUILA_GRAPHICS_RESOURCES_MESH_IMPORTER_H
#define AQUILA_GRAPHICS_RESOURCES_MESH_IMPORTER_H

#include "Aquila/Graphics/Resources/Mesh.h"
#include "Aquila/Graphics/Resources/Model/Model.h"

namespace Aquila::Graphics::Resources {

/// Reads a model file through the VFS. Every mesh in the file becomes one primitive and the whole
/// thing is centred on the origin. Blocks while it reads and parses. Any thread.
/// @param files_read when set, gets every other file the import opened (a glTF's .bin), for caches
/// @return nullopt when the file can't be read or parsed, the reason is logged
[[nodiscard]] Option<MeshData> import_mesh(const std::string &path, std::vector<std::string> *files_read = nullptr);

/// Same file, split: one part per mesh and material, the node tree and the materials. Nothing is centred. Textures
/// packed inside the file (.glb, data URIs) aren't read yet, a warning says so.
/// @param files_read when set, gets every other file the import opened
/// @return nullopt when the file can't be read or parsed, the reason is logged
[[nodiscard]] Option<Model> import_model(const std::string &path, std::vector<std::string> *files_read = nullptr);
}

#endif
