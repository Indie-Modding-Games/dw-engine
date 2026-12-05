#include "model_extractors.hpp"

#include <CoreYaml.hpp>
#include <ImageTimPacks.hpp>
#include <MapFile.hpp>
#include <ModelAnimation.hpp>
#include <ModelGltf.hpp>
#include <ModelMmd.hpp>
#include <ModelSkeleton.hpp>
#include <ModelTmd.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <utility>

#include "StaticModelScenes.hpp"
#include "asset_names.hpp"
#include "script_maps.hpp"

namespace dwe::dwx {

namespace {

using formats::disc::IsoFile;
using formats::image::Tim;

constexpr std::string_view AllTimPath = "CHDAT/ALLTIM.TIM";
constexpr std::string_view DigimonModelFolder = "CHDAT/MMD";
// The leaf of a Digimon's model asset, digimon/<slug>/model.
constexpr std::string_view ModelLeaf = "model";
// model.c: loadMMD puts 30 types in each MMD<n> folder.
constexpr std::size_t TypesPerModelFolder = 30;
// model.c: loadDigimonTexture reads 9 sectors per type.
constexpr std::uint32_t AllTimSlotSectors = 9;
constexpr std::uint32_t SectorBytes = 2048;
core::Result<const GameTables*> tablesOf(const Disc& disc) {
  if (disc.tables() == nullptr) {
    return core::fail("the executable is not a known version, so its tables cannot be read");
  }
  return disc.tables();
}

// Reads the TIM of one Digimon type: entry `type` of CHDAT/ALLTIM.TIM, without reading the whole
// pack.
core::Result<Tim> readDigimonTexture(const Disc& disc, std::size_t type) {
  const IsoFile* pack = disc.findFile(AllTimPath);
  if (pack == nullptr) {
    return core::fail(std::format("{} is not on the disc", AllTimPath));
  }
  const std::uint32_t slotBytes = AllTimSlotSectors * SectorBytes;
  if ((type + 1) * slotBytes > pack->size) {
    return core::fail(std::format("{} has no entry {}", AllTimPath, type));
  }
  const IsoFile slot{.path = pack->path,
                     .lba = pack->lba + (static_cast<std::uint32_t>(type) * AllTimSlotSectors),
                     .size = slotBytes};
  const auto bytes = formats::disc::readIsoFile(disc.source(), slot);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  return formats::image::readTim(*bytes);
}

std::vector<std::string> describe(std::span<const formats::model::TmdIssue> issues) {
  std::vector<std::string> lines;
  lines.reserve(issues.size());
  for (const auto& issue : issues) {
    lines.push_back(std::format("TMD object {} primitive {}: {}", issue.object, issue.primitive,
                                issue.message));
  }
  return lines;
}

std::vector<std::string> issuesOf(const formats::model::Tmd& tmd) {
  return describe(tmd.issues);
}

std::vector<std::string> notesOf(const formats::model::Tmd& tmd) {
  return describe(tmd.notes);
}

// Writes the model; when its textures do not fit, writes it again with UVs only and says why.
core::Result<std::vector<std::byte>>
writeModel(const formats::model::Tmd& tmd, std::span<const formats::model::SkeletonBone> skeleton,
           std::span<const formats::model::Animation> animations, const ModelTextures& textures,
           std::vector<std::string>& unknowns) {
  auto glb = formats::model::writeModelGlb(tmd, skeleton, animations, textures.textures);
  if (glb || textures.textures.empty()) {
    return glb;
  }
  unknowns.push_back(std::format("textures left out: {}", glb.error().message));
  return formats::model::writeModelGlb(tmd, skeleton, animations, {});
}

Extraction extractionOf(BuiltModel& model) {
  Extraction extraction;
  extraction.unknowns = std::move(model.unknowns);
  extraction.notes = std::move(model.notes);
  return extraction;
}

core::Result<Extraction> digimonOutput(core::Result<assets::AssetId> id,
                                       core::Result<BuiltModel> model) {
  if (!id) {
    return std::unexpected{id.error()};
  }
  if (!model) {
    return std::unexpected{model.error()};
  }
  Extraction extraction = extractionOf(*model);
  extraction.outputs.push_back(
      OutputFile{.id = *id, .extension = "glb", .bytes = std::move(model->glb)});
  return extraction;
}

// The model of a file without a skeleton and its variants, each one named after the file.
core::Result<Extraction> modelOutputs(std::string_view path, BuiltModel model) {
  Extraction extraction = extractionOf(model);
  const auto id = names::discModel(path, {});
  if (!id) {
    return std::unexpected{id.error()};
  }
  extraction.outputs.push_back(
      OutputFile{.id = *id, .extension = "glb", .bytes = std::move(model.glb)});
  for (auto& variant : model.variants) {
    const auto variantId = names::discModel(path, variant.name);
    if (!variantId) {
      return std::unexpected{variantId.error()};
    }
    extraction.outputs.push_back(
        OutputFile{.id = *variantId, .extension = "glb", .bytes = std::move(variant.glb)});
  }
  return extraction;
}

// The contract of a Digimon model as an output of the pack.
core::Result<OutputFile> contractOutput(const core::Result<assets::AssetId>& id,
                                        std::string_view skeleton,
                                        std::span<const formats::exe::SkeletonBone> bones,
                                        const BuiltModel& model) {
  if (!id) {
    return std::unexpected{id.error()};
  }
  const auto text = digimonContract(skeleton, bones, model);
  if (!text) {
    return std::unexpected{text.error()};
  }
  const auto bytes = std::as_bytes(std::span{*text});
  return OutputFile{
      .id = *id, .extension = "yaml", .bytes = std::vector<std::byte>(bytes.begin(), bytes.end())};
}

} // namespace

core::Result<std::string> digimonContract(std::string_view skeleton,
                                          std::span<const formats::exe::SkeletonBone> bones,
                                          const BuiltModel& model) {
  const auto quoted = [](std::string_view text) {
    return core::YamlNode::scalar(std::string{text}, core::YamlNode::ScalarStyle::Quoted);
  };
  core::YamlNode parents = core::YamlNode::sequence();
  for (const auto& bone : bones) {
    parents.append(core::YamlNode::scalar(std::to_string(bone.parentIndex)));
  }
  const auto namesOf = [&](std::span<const std::string> animations) {
    core::YamlNode names = core::YamlNode::sequence();
    for (const auto& animation : animations) {
      names.append(quoted(animation));
    }
    return names;
  };
  core::YamlNode contract = core::YamlNode::mapping();
  contract.set("model", quoted(std::format("{}.glb", ModelLeaf)));
  contract.set("skeleton", quoted(skeleton));
  contract.set("joint_parents", std::move(parents));
  contract.set("animations", namesOf(model.animations));
  if (!model.unconvertedAnimations.empty()) {
    contract.set("unconverted_animations", namesOf(model.unconvertedAnimations));
  }
  return core::emitYaml(contract);
}

core::Result<std::size_t> digimonTypeOfModel(std::string_view path,
                                             std::span<const std::string> fileNames) {
  if (!handlesDigimonModel(path)) {
    return core::fail(std::format("{} is not a Digimon model", path));
  }
  const auto folder = static_cast<std::size_t>(path[DigimonModelFolder.size()] - '0');
  const std::string_view name =
      path.substr(DigimonModelFolder.size() + 2, path.size() - DigimonModelFolder.size() - 6);
  for (std::size_t type = 0; type < fileNames.size(); ++type) {
    if (fileNames[type] == name && type / TypesPerModelFolder == folder) {
      return type;
    }
  }
  return core::fail(std::format("no Digimon type has the model {}", path));
}

core::Result<BuiltModel> buildDigimonModel(std::span<const std::byte> bytes, const Tim& texture,
                                           std::span<const formats::exe::SkeletonBone> bones) {
  const auto mmd = formats::model::readMmd(bytes);
  if (!mmd) {
    return std::unexpected{mmd.error()};
  }
  std::vector<formats::model::SkeletonBone> skeleton;
  std::ranges::transform(bones, std::back_inserter(skeleton),
                         [](const formats::exe::SkeletonBone& bone) {
                           return formats::model::SkeletonBone{.objIndex = bone.objIndex,
                                                               .parentIndex = bone.parentIndex};
                         });
  BuiltModel model{.glb = {},
                   .unknowns = issuesOf(mmd->tmd),
                   .notes = notesOf(mmd->tmd),
                   .variants = {},
                   .animations = {},
                   .unconvertedAnimations = {}};

  std::vector<formats::model::Animation> animations;
  for (std::size_t id = 0; id < mmd->animations.size(); ++id) {
    const auto& offset = mmd->animations[id];
    if (!offset) {
      continue;
    }
    auto animation = formats::model::simulateAnimation(
        bytes.subspan(*offset), static_cast<std::uint8_t>(id), skeleton.size());
    if (!animation) {
      model.unknowns.push_back(std::format("animation {}: {}", id, animation.error().message));
      model.unconvertedAnimations.push_back(formats::model::animationName(id));
      continue;
    }
    model.animations.push_back(formats::model::animationName(id));
    animations.push_back(std::move(*animation));
  }

  VramScene scene;
  scene.addTim(texture);
  const auto textures = textureModel(mmd->tmd, scene);
  if (!textures) {
    return std::unexpected{textures.error()};
  }
  model.unknowns.insert(model.unknowns.end(), textures->unresolved.begin(),
                        textures->unresolved.end());
  auto glb = writeModel(mmd->tmd, skeleton, animations, *textures, model.unknowns);
  if (!glb) {
    return std::unexpected{glb.error()};
  }
  model.glb = std::move(*glb);
  return model;
}

namespace {

// Scenes that hold every texel, grouped by the texels they give: the first group textures the
// model and each other one a variant named after its first scene.
std::vector<std::vector<std::size_t>> groupByTexels(const std::vector<ModelTextures>& drawn) {
  std::vector<std::vector<std::size_t>> groups;
  for (std::size_t i = 0; i < drawn.size(); ++i) {
    if (!drawn[i].unresolved.empty()) {
      continue;
    }
    const auto same = std::ranges::find_if(groups, [&](const std::vector<std::size_t>& group) {
      return drawn[group.front()].texels == drawn[i].texels;
    });
    if (same == groups.end()) {
      groups.push_back({i});
    } else {
      same->push_back(i);
    }
  }
  return groups;
}

std::string describeGroup(std::span<const NamedScene> scenes,
                          const std::vector<std::size_t>& group) {
  std::string text = std::format("what {} has in VRAM", scenes[group.front()].name);
  for (std::size_t i = 1; i < group.size(); ++i) {
    text += std::format("{}{}", i == 1 ? "; the same texels in " : ", ", scenes[group[i]].name);
  }
  return text;
}

// A node per object, none the parent of another, so each object stays where the file puts it.
std::vector<formats::model::SkeletonBone> flatSkeleton(const formats::model::Tmd& tmd) {
  std::vector<formats::model::SkeletonBone> skeleton;
  skeleton.reserve(tmd.objects.size());
  for (std::size_t i = 0; i < tmd.objects.size(); ++i) {
    skeleton.push_back({.objIndex = static_cast<std::int8_t>(i), .parentIndex = -1});
  }
  return skeleton;
}

} // namespace

core::Result<BuiltModel> buildStaticModel(std::span<const std::byte> bytes,
                                          std::span<const NamedScene> scenes) {
  const auto tmd = formats::model::readTmd(bytes);
  if (!tmd) {
    return std::unexpected{tmd.error()};
  }
  std::vector<ModelTextures> drawn;
  for (const NamedScene& scene : scenes) {
    auto textures = textureModel(*tmd, scene.scene);
    if (!textures) {
      return std::unexpected{textures.error()};
    }
    drawn.push_back(std::move(*textures));
  }
  BuiltModel model{.glb = {},
                   .unknowns = issuesOf(*tmd),
                   .notes = notesOf(*tmd),
                   .variants = {},
                   .animations = {},
                   .unconvertedAnimations = {}};

  const std::vector<std::vector<std::size_t>> groups = groupByTexels(drawn);
  const auto describe = [&](const std::vector<std::size_t>& group) {
    return describeGroup(scenes, group);
  };

  const std::vector<formats::model::SkeletonBone> skeleton = flatSkeleton(*tmd);

  ModelTextures textures;
  if (groups.empty() && !drawn.empty()) {
    for (std::size_t i = 1; i < drawn.size(); ++i) {
      model.unknowns.push_back(std::format("{} does not hold all its texels", scenes[i].name));
    }
    for (const std::string& unresolved : drawn.front().unresolved) {
      model.unknowns.push_back(std::format("{}: {}", scenes.front().name, unresolved));
    }
    model.notes.push_back(std::format("textured with what {} has in VRAM", scenes.front().name));
    textures = std::move(drawn.front());
  } else if (!groups.empty()) {
    for (std::size_t i = 0; i < drawn.size(); ++i) {
      if (!drawn[i].unresolved.empty()) {
        model.unknowns.push_back(std::format("{} does not hold all its texels", scenes[i].name));
      }
    }
    model.notes.push_back(std::format("textured with {}", describe(groups.front())));
    for (const auto& group : std::span(groups).subspan(1)) {
      auto glb = writeModel(*tmd, skeleton, {}, drawn[group.front()], model.unknowns);
      if (!glb) {
        return std::unexpected{glb.error()};
      }
      const std::string& name = scenes[group.front()].slug;
      model.notes.push_back(std::format("variant {}: textured with {}", name, describe(group)));
      model.variants.push_back({.name = name, .glb = std::move(*glb)});
    }
    textures = std::move(drawn[groups.front().front()]);
  } else {
    auto untextured = textureModel(*tmd, VramScene{});
    if (!untextured) {
      return std::unexpected{untextured.error()};
    }
    textures = std::move(*untextured);
  }
  model.texturedPrimitives = textures.texturedPrimitives;

  auto glb = writeModel(*tmd, skeleton, {}, textures, model.unknowns);
  if (!glb) {
    return std::unexpected{glb.error()};
  }
  model.glb = std::move(*glb);
  return model;
}

bool handlesDigimonModel(std::string_view path) {
  // CHDAT/MMD<digit>/<name>.MMD
  return path.starts_with(DigimonModelFolder) && path.size() > DigimonModelFolder.size() + 6 &&
         path[DigimonModelFolder.size()] >= '0' && path[DigimonModelFolder.size()] <= '9' &&
         path[DigimonModelFolder.size() + 1] == '/' && path.ends_with(".MMD") &&
         path.find('/', DigimonModelFolder.size() + 2) == std::string_view::npos;
}

core::Result<Extraction> extractDigimonModel(const Disc& disc, const IsoFile& file) {
  const auto game = tablesOf(disc);
  if (!game) {
    return std::unexpected{game.error()};
  }
  const formats::exe::ExecutableTables& tables = (*game)->tables;
  const auto type = digimonTypeOfModel(file.path, tables.digimonFileNames);
  if (!type) {
    return std::unexpected{type.error()};
  }
  if (*type >= tables.digimonSkeletons.size()) {
    return core::fail(std::format("Digimon type {} has no skeleton", *type));
  }
  const auto texture = readDigimonTexture(disc, *type);
  if (!texture) {
    return std::unexpected{texture.error()};
  }
  const auto bytes = formats::disc::readIsoFile(disc.source(), file);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  const auto& bones = tables.digimonSkeletons[*type];
  auto model = buildDigimonModel(*bytes, *texture, bones);
  if (!model) {
    return std::unexpected{model.error()};
  }
  auto contract = contractOutput(names::modelContract(*game, *type),
                                 names::digimonSlug(*game, *type), bones, *model);
  if (!contract) {
    return std::unexpected{contract.error()};
  }
  auto extraction = digimonOutput(names::digimonAsset(*game, *type, ModelLeaf), std::move(model));
  if (!extraction) {
    return extraction;
  }
  extraction->outputs.push_back(std::move(*contract));
  return extraction;
}

bool handlesStaticModel(std::string_view path) {
  return path.ends_with(".TMD");
}

core::Result<Extraction> extractStaticModel(const Disc& disc, const IsoFile& file) {
  const auto bytes = formats::disc::readIsoFile(disc.source(), file);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  const auto door = doorModelOf(file.path);
  const std::span<const ModelScenes> knownModels = knownScenes();
  const auto known = std::ranges::find(knownModels, file.path, &ModelScenes::model);
  SceneReport report;
  std::vector<NamedScene> scenes;
  // Why the model has no scene, and whether that is all there is to know about its texture.
  std::string_view noScene = "the code that draws it is not traced";
  bool noSceneUnderstood = false;
  if (door || known != knownModels.end()) {
    const auto game = tablesOf(disc);
    if (!game) {
      return std::unexpected{game.error()};
    }
    const std::vector<SceneSource> sources =
        door ? doorMaps((*game)->tables, *door)
             : std::vector<SceneSource>(known->scenes.begin(), known->scenes.end());
    scenes = readScenes(disc, **game, sources, report);
    if (std::ranges::none_of(sources, &SceneSource::used)) {
      noScene = door ? "no map's door data has this door, so the original never draws it"
                     : "the original never loads it";
      noSceneUnderstood = true;
    } else {
      noScene = "none of the places that draw it uploads an image";
      noSceneUnderstood = report.unknowns.empty();
    }
  }

  auto model = buildStaticModel(*bytes, scenes);
  if (!model) {
    return std::unexpected{model.error()};
  }
  model->unknowns.insert(model->unknowns.end(), report.unknowns.begin(), report.unknowns.end());
  model->notes.insert(model->notes.end(), report.notes.begin(), report.notes.end());
  if (scenes.empty() && model->texturedPrimitives > 0) {
    (noSceneUnderstood ? model->notes : model->unknowns)
        .push_back(std::format(
            "no texture: {}; its {} textured primitives keep their UVs on their texture page, "
            "without an image",
            noScene, model->texturedPrimitives));
  }
  const std::span<const RuntimeTexture> runtimes = runtimeTextures();
  const auto runtime = std::ranges::find(runtimes, file.path, &RuntimeTexture::model);
  if (runtime != runtimes.end()) {
    model->notes.push_back(std::format("the texture changes as it is drawn: {}", runtime->change));
  }
  return modelOutputs(file.path, std::move(*model));
}

} // namespace dwe::dwx
