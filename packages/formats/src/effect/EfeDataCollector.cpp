#include "EfeDataCollector.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <ranges>
#include <utility>

namespace dwe::formats::effect {

namespace {

constexpr std::uint32_t VectorSize = 12;
constexpr std::uint32_t Int32Size = 4;
constexpr std::uint32_t CollectorListEntrySize = 10;
constexpr std::uint32_t ListTerminatorSize = 2;
constexpr std::uint32_t KeyframeSize = 4;
constexpr std::uint32_t TileMapSize = 11 * 9;
constexpr std::uint32_t ClutColorSize = 8;
constexpr std::int32_t MaxClutColors = 16;
constexpr std::uint32_t ClutRowSize = 32;
constexpr std::uint32_t RibbonPointsSize = 10 * 8;
constexpr std::uint32_t CornerSize = 8;
// BTL_copyFromParentTransform and BTL_copyToParentTransform copy nothing for other sizes.
constexpr std::array<std::int32_t, 5> ParentFieldSizes = {12, 8, 4, 2, 1};

std::uint32_t bytesOf(EfeWidth width) {
  return static_cast<std::uint32_t>(width);
}

// The variable an instruction reads or writes itself, and its width, or nothing.
std::optional<std::pair<EfeVariable, EfeWidth>> accessedVariable(const EfeInstruction& in) {
  switch (in.opcode) {
  case EfeOpcode::LoadVariable:
  case EfeOpcode::PushVariable:
  case EfeOpcode::ApplyOperator:
  case EfeOpcode::BranchIf:
    return std::pair{in.variable, in.width};
  case EfeOpcode::LoadIndexed:
    return std::pair{in.variable, in.indexWidth};
  case EfeOpcode::PopToVariable:
    return std::pair{in.variable, EfeWidth::Int32};
  default:
    return std::nullopt;
  }
}

// The size of an argument whose kind alone gives it, or nothing.
std::optional<std::uint32_t> fixedSize(EfeArgKind kind) {
  switch (kind) {
  case EfeArgKind::Value:
  case EfeArgKind::Unused:
    return 0;
  case EfeArgKind::Int32:
    return Int32Size;
  case EfeArgKind::Vector:
  case EfeArgKind::Color:
    return VectorSize;
  case EfeArgKind::TileMap:
    return TileMapSize;
  case EfeArgKind::RibbonPoints:
    return RibbonPointsSize;
  default:
    return std::nullopt;
  }
}

// The bytes of a list of 10-byte entries that ends with an int16 below 0, or nothing if it runs
// out of the data.
std::optional<std::uint32_t> listSize(const ByteReader& reader, std::uint32_t dataEnd,
                                      std::int32_t offset) {
  for (auto at = static_cast<std::uint32_t>(offset); at + ListTerminatorSize <= dataEnd;
       at += CollectorListEntrySize) {
    if (static_cast<std::int16_t>(reader.u16(at).value_or(0)) < 0) {
      return at - static_cast<std::uint32_t>(offset) + ListTerminatorSize;
    }
  }
  return std::nullopt;
}

std::vector<bool> coveredBytes(std::span<const EfeDataItem> items, std::uint32_t dataEnd,
                               bool withTables) {
  std::vector<bool> covered(dataEnd, false);
  for (const EfeDataItem& item : items) {
    if (withTables || item.kind != EfeDataKind::Table) {
      std::fill_n(covered.begin() + item.offset, std::min(item.size, dataEnd - item.offset), true);
    }
  }
  return covered;
}

} // namespace

void EfeDataCollector::run() {
  for (std::size_t i = 0; i < scripts_->instructions.size(); ++i) {
    collectInstruction(i);
  }
  collectPushedAddresses();
  std::ranges::sort(items_, {}, &EfeDataItem::offset);
  extendTables();
  addGaps();
}

void EfeDataCollector::addItem(std::uint32_t from, std::int32_t offset, EfeDataItem item) {
  if (offset < 0 || static_cast<std::uint32_t>(offset) + item.size > dataEnd_ ||
      std::cmp_greater_equal(offset, dataEnd_)) {
    analysis_->issues.push_back(std::format("{:#06x}: addresses {:#06x}+{}, outside the data area",
                                            from, offset, item.size));
    return;
  }
  item.offset = static_cast<std::uint32_t>(offset);
  if (std::ranges::find(items_, item) == items_.end()) {
    items_.push_back(item);
  }
}

// The lists and keyframes whose size is read from the data; false, with an issue, when it cannot
// be.
bool EfeDataCollector::sizeFromData(const EfeInstruction& in, const EfeArg& arg,
                                    std::int32_t offset, EfeDataItem& item) {
  if (arg.kind == EfeArgKind::UvKeyframes) {
    const auto count = offset >= 0 ? reader_.s32(static_cast<std::uint32_t>(offset)) : std::nullopt;
    if (!count || *count < 0 || std::cmp_greater(*count, dataEnd_ / KeyframeSize)) {
      analysis_->issues.push_back(
          std::format("{:#06x}: the keyframes at {:#06x} have no valid count", in.offset, offset));
      return false;
    }
    item.size = Int32Size + (static_cast<std::uint32_t>(*count) * KeyframeSize);
    return true;
  }
  const auto size = offset >= 0 ? listSize(reader_, dataEnd_, offset) : std::nullopt;
  if (!size) {
    analysis_->issues.push_back(
        std::format("{:#06x}: the {} list at {:#06x} has no end in the data area", in.offset,
                    arg.name, offset));
    return false;
  }
  item.size = *size;
  return true;
}

// BTL_addClutLoadPrim copies 32 bytes from the colours plus twice the index.
void EfeDataCollector::sizeClutRow(const EfeArg& arg,
                                   std::span<const std::optional<std::size_t>> args,
                                   std::int32_t& offset, EfeDataItem& item) const {
  if (const auto index = binder_->immediate(args[arg.related])) {
    offset += *index * 2;
    item.size = ClutRowSize;
  } else if (const auto indices = binder_->moduloRange(args[arg.related])) {
    item.size = ClutRowSize + (static_cast<std::uint32_t>(*indices - 1) * 2);
    item.count = static_cast<std::int16_t>(*indices);
  } else {
    item.bounded = false;
  }
}

void EfeDataCollector::sizeTileOffsets(const EfeArg& arg,
                                       std::span<const std::optional<std::size_t>> args,
                                       EfeDataItem& item) const {
  const auto map = binder_->baseAddress(args[arg.related]);
  const auto tiles = map && *map >= 0 ? reader_.bytes(static_cast<std::uint32_t>(*map), TileMapSize)
                                      : std::nullopt;
  item.bounded = tiles.has_value();
  if (tiles) {
    const auto highest = std::ranges::max(*tiles | std::views::transform([](std::byte b) {
      return std::to_integer<std::uint32_t>(b);
    }));
    item.size = (highest + 1) * 2;
  }
}

// The arguments whose size follows from the immediate of a related argument.
void EfeDataCollector::sizeFromRelated(const EfeArg& arg,
                                       std::span<const std::optional<std::size_t>> args,
                                       std::int32_t& offset, EfeDataItem& item) const {
  using enum EfeArgKind;
  if (arg.kind == ClutRow) {
    sizeClutRow(arg, args, offset, item);
    return;
  }
  if (arg.kind == TileOffsets) {
    sizeTileOffsets(arg, args, item);
    return;
  }
  const auto related = binder_->immediate(args[arg.related]);
  item.bounded = related.has_value();
  if (!related) {
    return;
  }
  const std::int32_t value = *related;
  if (arg.kind == ParentField && std::ranges::contains(ParentFieldSizes, value)) {
    item.size = static_cast<std::uint32_t>(value);
  } else if (arg.kind == Int32Array && value > 0) {
    item.size = static_cast<std::uint32_t>(value) * Int32Size;
  } else if (arg.kind == ClutColors && value >= 1 && value <= MaxClutColors) {
    item.size = static_cast<std::uint32_t>(value) * ClutColorSize;
  } else if (arg.kind == QuadCorner && value < 0) {
    item.size = CornerSize;
  }
}

void EfeDataCollector::addArgument(const EfeInstruction& in, const EfeArg& arg,
                                   std::span<const std::optional<std::size_t>> args,
                                   std::int32_t offset) {
  using enum EfeArgKind;
  if (arg.kind == Code) {
    return;
  }
  EfeDataItem item{.size = 0, .kind = EfeDataKind::Argument, .argKind = arg.kind};
  if (const auto fixed = fixedSize(arg.kind)) {
    item.size = *fixed;
  } else if (arg.kind == BoneOffsets || arg.kind == ParallaxSprites || arg.kind == UvKeyframes) {
    if (!sizeFromData(in, arg, offset, item)) {
      return;
    }
  } else {
    sizeFromRelated(arg, args, offset, item);
  }
  addItem(in.offset, offset, item);
}

void EfeDataCollector::collectInstruction(std::size_t i) {
  const EfeInstruction& in = scripts_->instructions[i];
  if (const auto variable = accessedVariable(in);
      variable && variable->first.space == EfeSpace::Base) {
    addItem(in.offset, variable->first.offset,
            {.size = bytesOf(variable->second),
             .kind = EfeDataKind::Variable,
             .width = variable->second});
  }
  if (in.opcode == EfeOpcode::LoadIndexed) {
    addItem(in.offset, in.target, {.size = 0, .kind = EfeDataKind::Table, .width = in.width});
  }
  if (in.opcode == EfeOpcode::Spawn) {
    if (in.count < 0 || in.stride < 0) {
      analysis_->issues.push_back(std::format("{:#06x}: a negative instance table", in.offset));
      return;
    }
    addItem(in.offset, in.target,
            {.size = static_cast<std::uint32_t>(in.count) * static_cast<std::uint32_t>(in.stride),
             .kind = EfeDataKind::Instances,
             .count = in.count,
             .stride = in.stride});
  }
  if (in.opcode == EfeOpcode::SubOp) {
    const EfeSubOpSpec& spec = efeSubOp(in.subOp);
    for (std::size_t k = 0; k < spec.args.size(); ++k) {
      if (const auto address = binder_->baseAddress(analysis_->arguments[i][k])) {
        addArgument(in, spec.args[k], analysis_->arguments[i], *address);
      }
    }
  }
}

// An address pushed for anything but a sub-op argument, such as a call's: the width it was
// written with.
void EfeDataCollector::collectPushedAddresses() {
  const auto& instructions = scripts_->instructions;
  for (std::size_t i = 0; i < instructions.size(); ++i) {
    const EfeInstruction& in = instructions[i];
    if (in.opcode != EfeOpcode::PushAddress || in.variable.space != EfeSpace::Base || isBound(i)) {
      continue;
    }
    const unsigned declared = in.variant();
    if (declared == 1 || declared == 2 || declared == 4) {
      addItem(in.offset, in.variable.offset,
              {.size = declared,
               .kind = EfeDataKind::Variable,
               .width = static_cast<EfeWidth>(declared)});
    }
  }
}

bool EfeDataCollector::isBound(std::size_t push) const {
  for (std::size_t i = 0; i < analysis_->arguments.size(); ++i) {
    if (scripts_->instructions[i].opcode == EfeOpcode::SubOp &&
        std::ranges::contains(analysis_->arguments[i], std::optional{push})) {
      return true;
    }
  }
  return false;
}

// A table runs from its base up to the next byte another item covers, past a variable that is its
// first element.
void EfeDataCollector::extendTables() {
  const std::vector<bool> covered = coveredBytes(items_, dataEnd_, false);
  for (EfeDataItem& table : items_) {
    if (table.kind != EfeDataKind::Table) {
      continue;
    }
    std::uint32_t end = table.offset + bytesOf(table.width);
    while (end < dataEnd_ && !covered[end]) {
      ++end;
    }
    table.size = std::min(end, dataEnd_) - table.offset;
  }
}

// Bytes no item covers are unused: nothing else in the interpreter forms a data address. A read
// with no known end may run into the gaps after it, which stay unreferenced.
void EfeDataCollector::addGaps() {
  const std::vector<bool> covered = coveredBytes(items_, dataEnd_, true);
  std::optional<std::uint32_t> open;
  for (const EfeDataItem& item : items_) {
    if (!item.bounded && (!open || item.offset < *open)) {
      open = item.offset;
    }
  }
  analysis_->data = items_;
  for (std::uint32_t at = 0; at < dataEnd_;) {
    if (covered[at]) {
      ++at;
      continue;
    }
    std::uint32_t end = at;
    while (end < dataEnd_ && !covered[end]) {
      ++end;
    }
    addGap(at, end, open);
    at = end;
  }
  std::ranges::stable_sort(analysis_->data, {}, &EfeDataItem::offset);
}

void EfeDataCollector::addGap(std::uint32_t at, std::uint32_t end,
                              std::optional<std::uint32_t> open) {
  bool fill = true;
  for (std::uint32_t byte = at; byte < end; ++byte) {
    fill = fill && reader_.u8(byte) == std::to_integer<std::uint8_t>(EfeFill);
  }
  const bool reachable = !fill && open && *open <= at;
  EfeDataKind kind = EfeDataKind::Unused;
  if (fill) {
    kind = EfeDataKind::Fill;
  } else if (reachable) {
    kind = EfeDataKind::Unreferenced;
  }
  analysis_->data.push_back({.offset = at, .size = end - at, .kind = kind});
  if (reachable) {
    analysis_->issues.push_back(std::format(
        "{:#06x}-{:#06x}: data that no instruction addresses, after a read at {:#06x} with no known end",
        at, end, *open));
  }
}

} // namespace dwe::formats::effect
