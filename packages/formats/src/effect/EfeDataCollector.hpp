#pragma once

#include <ByteReader.hpp>
#include <EfeAnalysis.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "EfeArgumentBinder.hpp"

namespace dwe::formats::effect {

// The items of the data area the instructions and sub-op arguments address, and the gaps between
// them.
class EfeDataCollector {
public:
  EfeDataCollector(std::span<const std::byte> payload, std::uint32_t dataEnd,
                   const EfeArgumentBinder& binder, const EfeScripts& scripts,
                   EfeAnalysis& analysis)
      : reader_(payload), dataEnd_(dataEnd), binder_(&binder), scripts_(&scripts),
        analysis_(&analysis) {}

  // Fills analysis.data.
  void run();

private:
  void addItem(std::uint32_t from, std::int32_t offset, EfeDataItem item);
  [[nodiscard]] bool sizeFromData(const EfeInstruction& in, const EfeArg& arg, std::int32_t offset,
                                  EfeDataItem& item);
  void sizeClutRow(const EfeArg& arg, std::span<const std::optional<std::size_t>> args,
                   std::int32_t& offset, EfeDataItem& item) const;
  void sizeTileOffsets(const EfeArg& arg, std::span<const std::optional<std::size_t>> args,
                       EfeDataItem& item) const;
  void sizeFromRelated(const EfeArg& arg, std::span<const std::optional<std::size_t>> args,
                       std::int32_t& offset, EfeDataItem& item) const;
  void addArgument(const EfeInstruction& in, const EfeArg& arg,
                   std::span<const std::optional<std::size_t>> args, std::int32_t offset);
  void collectInstruction(std::size_t i);
  void collectPushedAddresses();
  [[nodiscard]] bool isBound(std::size_t push) const;
  void extendTables();
  void addGaps();
  void addGap(std::uint32_t at, std::uint32_t end, std::optional<std::uint32_t> open);

  ByteReader reader_;
  std::uint32_t dataEnd_;
  const EfeArgumentBinder* binder_;
  const EfeScripts* scripts_;
  EfeAnalysis* analysis_;
  std::vector<EfeDataItem> items_;
};

} // namespace dwe::formats::effect
