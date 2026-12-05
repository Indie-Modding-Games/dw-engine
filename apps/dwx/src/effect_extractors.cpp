#include "effect_extractors.hpp"

#include <CoreYaml.hpp>
#include <DiscIso9660.hpp>
#include <EfeAnalysis.hpp>
#include <EffectEfeFile.hpp>
#include <EffectEfeScript.hpp>
#include <EffectEfeYaml.hpp>
#include <ImageTim.hpp>

#include <algorithm>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "asset_names.hpp"
#include "image_extractors.hpp"
#include "model_extractors.hpp"
#include "model_textures.hpp"

namespace dwe::dwx {

namespace {

namespace fx = formats::effect;
using core::YamlNode;

constexpr std::string_view EffectPath = "ETCHI/EFEDAT.EFE";

YamlNode quotedNode(std::string text) {
  return YamlNode::scalar(std::move(text), YamlNode::ScalarStyle::Quoted);
}

YamlNode numberNode(std::int64_t value) {
  return YamlNode::scalar(std::to_string(value));
}

core::Result<OutputFile> yamlFile(const core::Result<assets::AssetId>& id, const YamlNode& node) {
  if (!id) {
    return std::unexpected{id.error()};
  }
  const auto text = core::emitYaml(node);
  if (!text) {
    return std::unexpected{text.error()};
  }
  const auto bytes = std::as_bytes(std::span{*text});
  return OutputFile{
      .id = *id, .extension = "yaml", .bytes = std::vector<std::byte>(bytes.begin(), bytes.end())};
}

// Ranges of the bytes that are not the fill byte, from the given offset of the file on.
std::vector<std::string> nonFillRanges(std::span<const std::byte> bytes, std::size_t fileOffset) {
  std::vector<std::string> ranges;
  for (std::size_t at = 0; at < bytes.size();) {
    if (bytes[at] == fx::EfeFill) {
      ++at;
      continue;
    }
    std::size_t end = at;
    while (end < bytes.size() && bytes[end] != fx::EfeFill) {
      ++end;
    }
    ranges.push_back(std::format("{:#x}-{:#x}", fileOffset + at, fileOffset + end));
    at = end;
  }
  return ranges;
}

// The name effect.yaml gives a file of its own folder.
std::string siblingFile(std::string_view id, std::string_view extension) {
  return std::format("{}.{}", id.substr(id.rfind('/') + 1), extension);
}

std::string joined(const std::vector<std::string>& parts) {
  std::string text;
  for (const auto& part : parts) {
    text += (text.empty() ? "" : ", ") + part;
  }
  return text;
}

// What one slot adds to the extraction: its outputs, and its unknowns and notes, each named by
// the slot.
class SlotReport {
public:
  SlotReport(Extraction& extraction, std::size_t slot, std::size_t slotOffset)
      : extraction_(&extraction), slot_(slot), slotOffset_(slotOffset) {}

  [[nodiscard]] std::size_t slotOffset() const { return slotOffset_; }
  [[nodiscard]] Extraction& extraction() const { return *extraction_; }

  [[nodiscard]] std::size_t fileOffset(std::int32_t payloadOffset) const {
    return slotOffset_ + fx::EfeHeaderSize + static_cast<std::size_t>(payloadOffset);
  }

  void unknown(std::string text) {
    extraction_->unknowns.push_back(std::format("slot {}: {}", slot_, std::move(text)));
  }

  void note(std::string text) {
    extraction_->notes.push_back(std::format("slot {}: {}", slot_, std::move(text)));
  }

  void add(core::Result<OutputFile> output) {
    if (!output) {
      unknown(std::format("not written: {}", output.error().message));
      return;
    }
    extraction_->outputs.push_back(std::move(*output));
  }

private:
  Extraction* extraction_;
  std::size_t slot_;
  std::size_t slotOffset_;
};

// What the slots of a file hold, added up for the file's notes.
struct SlotCounts {
  std::size_t instructions = 0;
  std::size_t models = 0;
  std::size_t unusedRanges = 0;
  std::size_t unusedBytes = 0;
};

// One slot of the file: its assets, and what the report should say about it.
class SlotExtractor {
public:
  SlotExtractor(Extraction& extraction, const GameTables* tables, std::string_view source,
                std::size_t slot, std::size_t slotOffset)
      : report_(extraction, slot, slotOffset), tables_(tables), source_(source), slot_(slot) {}

  void extract(std::span<const std::byte> bytes) {
    const auto header = fx::readEfeHeader(bytes);
    if (!header) {
      report_.unknown(std::format("{:#x}-{:#x} not read: {}", report_.slotOffset(),
                                  report_.slotOffset() + bytes.size(), header.error().message));
      return;
    }
    const std::span<const std::byte> payload = fx::efePayload(bytes, *header);
    writeScripts(payload, *header);
    writeTexture(payload, *header);
    if (header->tmdEnd > header->tmdStart) {
      writeModel(payload, *header);
    }
    // Last, so that it names only the files the slot did write.
    writeEffect(*header);
    checkPadding(bytes.subspan(fx::EfeHeaderSize + static_cast<std::size_t>(header->dataEnd)),
                 *header);
  }

  [[nodiscard]] const SlotCounts& counts() const { return counts_; }

private:
  [[nodiscard]] std::uint32_t expectedId() const {
    return static_cast<std::uint32_t>(fx::EfeEffectIdBase + slot_);
  }

  void writeEffect(const fx::EfeHeader& header) {
    YamlNode root = YamlNode::mapping();
    root.set("slot", numberNode(static_cast<std::int64_t>(slot_)));
    const bool named = tables_ != nullptr && slot_ < tables_->ids.moves.size();
    root.set("move", named ? quotedNode(tables_->ids.moves[slot_]) : YamlNode::scalar("null"));
    root.set("header", fx::efeHeaderToYaml(header));
    root.set("uv_anim_count", numberNode((header.uvAnimsEnd - header.uvAnims) /
                                         static_cast<std::int32_t>(fx::EfeUvAnimSize)));
    const bool matches = std::cmp_equal(header.effectId, expectedId());
    root.set("loads", YamlNode::scalar(matches ? "true" : "false"));
    if (texture_) {
      root.set("texture", quotedNode(*texture_));
    }
    if (model_) {
      root.set("model", quotedNode(*model_));
    }
    if (!matches) {
      // BTL_setupLoadedEFEFile compares the stored id with the one it asked for and gives up on the
      // slot.
      report_.note(std::format(
          "its effect id is {:#x}, not {:#x}: the original refuses to load it "
          "(BTL_setupLoadedEFEFile), so the technique shows no effect; extracted as stored",
          header.effectId, expectedId()));
    }
    report_.add(yamlFile(names::effectAsset(tables_, slot_, "effect"), root));
  }

  void writeScripts(std::span<const std::byte> payload, const fx::EfeHeader& header) {
    const auto scripts = fx::decodeEfeScripts(payload, header);
    if (!scripts) {
      report_.unknown(std::format("scripts {:#x}-{:#x} not decoded: {}",
                                  report_.fileOffset(header.startScript),
                                  report_.fileOffset(header.uvAnims), scripts.error().message));
      return;
    }
    const auto analysis = fx::analyzeEfeScripts(payload, header, *scripts);
    if (!analysis) {
      report_.unknown(std::format("data area {:#x}-{:#x} not followed: {}", report_.fileOffset(0),
                                  report_.fileOffset(header.startScript),
                                  analysis.error().message));
      return;
    }
    // The analysis counts from the slot's base, as script.yaml does.
    for (const auto& issue : analysis->issues) {
      report_.unknown(std::format("base {:#x}: {}", report_.fileOffset(0), issue));
    }
    std::vector<std::string> unused;
    for (const fx::EfeDataItem& item : analysis->data) {
      if (item.kind == fx::EfeDataKind::Unused) {
        unused.push_back(std::format("{:#06x}-{:#06x}", item.offset, item.offset + item.size));
        counts_.unusedBytes += item.size;
      }
    }
    if (!unused.empty()) {
      report_.note(std::format("base {:#x}: unused data, kept in script.yaml: {}",
                               report_.fileOffset(0), joined(unused)));
      counts_.unusedRanges += unused.size();
    }
    fx::EfeYamlIds ids;
    if (tables_ != nullptr) {
      ids.digimon = tables_->ids.digimon;
    }
    report_.add(yamlFile(names::effectAsset(tables_, slot_, "script"),
                         fx::efeScriptToYaml(payload, header, *scripts, *analysis, ids)));
    counts_.instructions += scripts->instructions.size();
  }

  void writeTexture(std::span<const std::byte> payload, const fx::EfeHeader& header) {
    const std::span<const std::byte> bytes =
        payload.subspan(static_cast<std::size_t>(header.timStart),
                        static_cast<std::size_t>(header.timEnd - header.timStart));
    const auto tim = formats::image::readTim(bytes);
    if (!tim) {
      report_.unknown(std::format("TIM {:#x}-{:#x} not read: {}",
                                  report_.fileOffset(header.timStart),
                                  report_.fileOffset(header.timEnd), tim.error().message));
      return;
    }
    if (tim->byteSize != bytes.size()) {
      report_.unknown(std::format("{:#x}-{:#x} after the TIM",
                                  report_.fileOffset(header.timStart) + tim->byteSize,
                                  report_.fileOffset(header.timEnd)));
    }
    tim_ = *tim;
    const auto id = names::effectAsset(tables_, slot_, "texture");
    if (!id) {
      report_.unknown(std::format("texture not written: {}", id.error().message));
      return;
    }
    const auto added = addTimImage(
        report_.extraction(), *id, *tim,
        TimPlace{.source = source_, .entry = slot_, .offset = report_.fileOffset(header.timStart)});
    if (!added) {
      report_.unknown(std::format("texture not written: {}", added.error().message));
      return;
    }
    // A TIM that cannot be encoded adds no PNG, only an unknown.
    if (std::ranges::contains(report_.extraction().outputs, *id, &OutputFile::id)) {
      texture_ = siblingFile(id->str(), "png");
    }
  }

  void writeModel(std::span<const std::byte> payload, const fx::EfeHeader& header) {
    const std::span<const std::byte> stored =
        payload.subspan(static_cast<std::size_t>(header.tmdStart),
                        static_cast<std::size_t>(header.tmdEnd - header.tmdStart));
    const auto gaps = fx::efeModelGaps(stored);
    if (!gaps) {
      report_.unknown(std::format("TMD {:#x}-{:#x} not read: {}",
                                  report_.fileOffset(header.tmdStart),
                                  report_.fileOffset(header.tmdEnd), gaps.error().message));
      return;
    }
    for (const auto& gap : *gaps) {
      report_.unknown(std::format("TMD bytes {:#x}-{:#x} that no part of it covers",
                                  report_.fileOffset(header.tmdStart) + gap.offset,
                                  report_.fileOffset(header.tmdStart) + gap.offset + gap.size));
    }
    // The model as the original draws it from cell 0: texture page and CLUT rewritten, the TIM
    // moved there.
    std::vector<std::byte> placed(stored.begin(), stored.end());
    const fx::EfeVramCell cell = *fx::efeVramCell(0);
    if (const auto moved = fx::placeEfeModel(placed, cell); !moved) {
      report_.unknown(std::format("TMD {:#x}-{:#x} not placed: {}",
                                  report_.fileOffset(header.tmdStart),
                                  report_.fileOffset(header.tmdEnd), moved.error().message));
      return;
    }
    std::vector<NamedScene> scenes;
    if (tim_) {
      formats::image::Tim texture = *tim_;
      texture.imageRect.x = cell.pixelX;
      texture.imageRect.y = cell.pixelY;
      texture.clutRect.x = cell.clutX;
      texture.clutRect.y = cell.clutY;
      NamedScene scene{.name = "effect cell 0", .slug = "cell0", .scene = {}};
      scene.scene.addTim(texture);
      scenes.push_back(std::move(scene));
    }
    auto model = buildStaticModel(placed, scenes);
    if (!model) {
      report_.unknown(std::format("model not built: {}", model.error().message));
      return;
    }
    if (scenes.empty() && model->texturedPrimitives > 0) {
      report_.unknown(std::format(
          "no texture: the slot's TIM could not be read; its {} textured primitives keep their "
          "UVs on their texture page, without an image",
          model->texturedPrimitives));
    }
    for (auto& text : model->unknowns) {
      report_.unknown(std::move(text));
    }
    for (auto& text : model->notes) {
      // Every model is textured from cell 0; the file's notes say so once.
      if (!text.starts_with("textured with")) {
        report_.note(std::move(text));
      }
    }
    const auto id = names::effectAsset(tables_, slot_, "model");
    if (!id) {
      report_.unknown(std::format("model not written: {}", id.error().message));
      return;
    }
    report_.extraction().outputs.push_back(
        OutputFile{.id = *id, .extension = "glb", .bytes = std::move(model->glb)});
    model_ = siblingFile(id->str(), "glb");
    ++counts_.models;
  }

  void checkPadding(std::span<const std::byte> padding, const fx::EfeHeader& header) {
    const auto stale = nonFillRanges(padding, report_.fileOffset(header.dataEnd));
    if (!stale.empty()) {
      // The header bounds what the original reads; past dataEnd nothing points, so these are
      // leftovers.
      report_.note(
          std::format("bytes past the slot's data that are not fill and that no offset reaches: {}",
                      joined(stale)));
    }
  }

  SlotReport report_;
  const GameTables* tables_;
  std::string_view source_;
  std::size_t slot_;
  std::optional<formats::image::Tim> tim_;
  SlotCounts counts_;
  std::optional<std::string> texture_;
  std::optional<std::string> model_;
};

} // namespace

bool handlesEffectFile(std::string_view path) {
  return path == EffectPath;
}

core::Result<Extraction> extractEffects(std::span<const std::byte> bytes, const GameTables* tables,
                                        std::string_view source) {
  const auto slotCount = fx::efeSlotCount(bytes.size());
  if (!slotCount) {
    return std::unexpected{slotCount.error()};
  }
  Extraction extraction;
  std::vector<std::string> empty;
  std::size_t used = 0;
  std::size_t instructions = 0;
  std::size_t models = 0;
  std::size_t unusedRanges = 0;
  std::size_t unusedBytes = 0;
  std::size_t unusedSlots = 0;
  for (std::size_t slot = 0; slot < *slotCount; ++slot) {
    const auto slotBytes = fx::efeSlot(bytes, slot);
    if (!slotBytes) {
      return std::unexpected{slotBytes.error()};
    }
    if (fx::isEmptyEfeSlot(*slotBytes)) {
      empty.push_back(std::to_string(slot));
      continue;
    }
    SlotExtractor extractor{extraction, tables, source, slot, slot * fx::EfeSlotSize};
    extractor.extract(*slotBytes);
    const SlotCounts& counts = extractor.counts();
    instructions += counts.instructions;
    models += counts.models;
    unusedRanges += counts.unusedRanges;
    unusedBytes += counts.unusedBytes;
    unusedSlots += counts.unusedRanges > 0 ? 1 : 0;
    ++used;
  }
  extraction.notes.push_back(
      std::format("{} effect slots of {:#x} bytes, one per technique; {} in use with {} "
                  "script instructions and {} models",
                  *slotCount, fx::EfeSlotSize, used, instructions, models));
  if (!empty.empty()) {
    extraction.notes.push_back(
        std::format("slots that are all fill, which no technique uses: {}", joined(empty)));
  }
  if (unusedRanges > 0) {
    extraction.notes.push_back(std::format(
        "unused data: {} ranges ({} bytes in {} slots), kept in script.yaml as kind unused; for each, {}",
        unusedRanges, unusedBytes, unusedSlots, fx::EfeUnusedReason));
  }
  extraction.notes.emplace_back(
      "each slot's UV animation and sub-effect rooms are workspace: the loader clears some fields and the scripts "
      "write the rest before reading them, so what the file stores there is not data");
  extraction.notes.emplace_back(
      "the original ignores the TIM positions in the file: it uploads each loaded effect to one of 16 VRAM cells "
      "(BTL_setupLoadedEFEFile); models are textured as cell 0 holds them");
  return extraction;
}

core::Result<Extraction> extractEffectFile(const Disc& disc, const formats::disc::IsoFile& file) {
  const auto bytes = formats::disc::readIsoFile(disc.source(), file);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  return extractEffects(*bytes, disc.tables(), file.path);
}

} // namespace dwe::dwx
