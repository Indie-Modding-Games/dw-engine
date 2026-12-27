#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <ModelData.hpp>
#include <PackManifest.hpp>
#include <VirtualFileSystem.hpp>

#include <cgltf.h>

#include <algorithm>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "messages.hpp"
#include "model/ModelReader.hpp"

namespace dwe::assets {

namespace {

struct DataCgltfDeleter {
  void operator()(cgltf_data* data) const { cgltf_free(data); }
};
using CgltfData = std::unique_ptr<cgltf_data, DataCgltfDeleter>;

std::string_view dataResultText(cgltf_result result) {
  switch (result) {
  case cgltf_result_success:
    return "success";
  case cgltf_result_data_too_short:
    return "the data is too short";
  case cgltf_result_unknown_format:
    return "unknown format";
  case cgltf_result_invalid_json:
    return "invalid JSON";
  case cgltf_result_invalid_gltf:
    return "invalid glTF";
  case cgltf_result_invalid_options:
    return "invalid options";
  case cgltf_result_file_not_found:
    return "a buffer is in another file";
  case cgltf_result_io_error:
    return "I/O error";
  case cgltf_result_out_of_memory:
    return "out of memory";
  case cgltf_result_legacy_gltf:
    return "glTF 1.0 is not supported";
  case cgltf_result_max_enum:
    break;
  }
  return "unknown error";
}

} // namespace

glm::mat4 NodeTransform::matrix() const {
  return glm::translate(glm::mat4{1.0F}, translation) * glm::mat4_cast(rotation) *
         glm::scale(glm::mat4{1.0F}, scale);
}

const AnimationClip* ModelData::findClip(std::uint32_t id) const {
  const auto found = std::ranges::find(clips, std::optional<std::uint32_t>{id}, &AnimationClip::id);
  return found != clips.end() ? &*found : nullptr;
}

const AnimationClip* ModelData::findClip(std::string_view name) const {
  const auto found = std::ranges::find(clips, name, &AnimationClip::name);
  return found != clips.end() ? &*found : nullptr;
}

core::Result<ModelData> parseModel(std::span<const std::byte> glb) {
  cgltf_options options{};
  options.type = cgltf_file_type_glb;
  cgltf_data* raw = nullptr;
  if (const cgltf_result result = cgltf_parse(&options, glb.data(), glb.size(), &raw);
      result != cgltf_result_success) {
    return core::fail(std::format("not a binary glTF: {}", dataResultText(result)));
  }
  const CgltfData data{raw};
  if (const cgltf_result result = cgltf_load_buffers(&options, data.get(), nullptr);
      result != cgltf_result_success) {
    return core::fail(std::format("cannot load the model's buffers: {}", dataResultText(result)));
  }
  if (const cgltf_result result = cgltf_validate(data.get()); result != cgltf_result_success) {
    return core::fail(std::format("the model is not valid glTF: {}", dataResultText(result)));
  }
  return readModelData(*data);
}

core::Result<ModelData> loadModel(const VirtualFileSystem& vfs, const AssetId& id) {
  const auto bytes = vfs.read(id);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  auto model = parseModel(*bytes);
  if (!model) {
    return core::fail(std::format("model {}: {}", id.str(), model.error().message));
  }
  return model;
}

bool hasRenewedModel(const VirtualFileSystem& vfs, const AssetId& id) {
  return vfs.styled(id, MapArtStyle) != nullptr;
}

core::Result<ModelData> loadMapModel(const VirtualFileSystem& vfs, const AssetId& id,
                                     bool renewed) {
  if (const AssetSource* source = renewed ? vfs.styled(id, MapArtStyle) : nullptr) {
    auto model = vfs.read(*source).and_then(parseModel);
    if (model) {
      return model;
    }
    core::logWarning(
        "{}", core::formatMessage(messages::RenewedModelNotUsed, id.str(), model.error().message));
  }
  return loadModel(vfs, id);
}

core::Result<ModelData> loadModelById(const VirtualFileSystem& vfs, std::string_view assetId) {
  const auto id = AssetId::parse(assetId);
  if (!id) {
    return std::unexpected{id.error()};
  }
  return loadModel(vfs, *id);
}

bool clipMoves(const AnimationClip& clip) {
  return std::ranges::any_of(clip.channels, [](const AnimationChannel& channel) {
    return std::ranges::any_of(
        channel.values, [&](const glm::vec4& value) { return value != channel.values.front(); });
  });
}

std::vector<std::uint32_t> addClipStandIns(ModelData& model,
                                           const std::map<std::uint32_t, std::uint32_t>& standIns) {
  std::vector<std::uint32_t> added;
  for (const auto& [missing, copied] : standIns) {
    const AnimationClip* own = model.findClip(missing);
    if (own != nullptr && clipMoves(*own)) {
      continue;
    }
    const AnimationClip* source = model.findClip(copied);
    if (source == nullptr) {
      continue;
    }
    AnimationClip clip = *source;
    clip.name = std::format("{} as {}", source->name, missing);
    clip.id = missing;
    // The copy may move the clips: the source is not used past here.
    if (const auto slot =
            std::ranges::find(model.clips, std::optional{missing}, &AnimationClip::id);
        slot != model.clips.end()) {
      *slot = std::move(clip);
    } else {
      model.clips.push_back(std::move(clip));
    }
    added.push_back(missing);
  }
  return added;
}

} // namespace dwe::assets
