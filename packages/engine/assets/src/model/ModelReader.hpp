#pragma once

#include <CoreError.hpp>
#include <ModelData.hpp>

#include <cgltf.h>

namespace dwe::assets {

// Reads a validated glTF into the engine's model, one step per part: nodes, images, materials, the
// skin, the meshes and the animations.
core::Result<ModelData> readModelData(const cgltf_data& data);

core::Result<void> readModelImages(const cgltf_data& data, ModelData& model);
core::Result<void> readModelMaterials(const cgltf_data& data, ModelData& model);
// Every mesh a node uses; a model with a skin draws only skinned meshes, a model without one
// bakes each mesh's node transform into its vertices.
core::Result<void> readModelMeshes(const cgltf_data& data, ModelData& model);
core::Result<void> readModelClips(const cgltf_data& data, ModelData& model);

} // namespace dwe::assets
