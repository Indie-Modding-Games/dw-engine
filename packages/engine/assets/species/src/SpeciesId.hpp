#pragma once

#include <dwe/core/error.hpp>

#include <compare>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::species {

// Splits the author from the name in a species id: `author.name`.
inline constexpr char SpeciesIdSeparator = '.';

// The id of a species folder, `author.name` (D10): the folder's name and the `id` of its
// species.yaml. Each part is lowercase letters, digits and underscores. The tables, saves and
// scripts still name a species by its content id (`author:name`, assets::ContentId) until the
// central tables go (A5).
class SpeciesId {
public:
  static core::Result<SpeciesId> parse(std::string_view text);
  // The species of a content id `author:name`; nothing for any other id.
  static std::optional<SpeciesId> fromContentId(std::string_view contentId);

  [[nodiscard]] const std::string& str() const { return text_; }
  [[nodiscard]] std::string_view author() const;
  [[nodiscard]] std::string_view name() const;
  // How the tables, saves and scripts name it: `author:name`.
  [[nodiscard]] std::string contentId() const;
  // The folder of its assets in the virtual file system: `digimon/author/name`.
  [[nodiscard]] std::string assetFolder() const;

  friend bool operator==(const SpeciesId&, const SpeciesId&) = default;
  friend auto operator<=>(const SpeciesId&, const SpeciesId&) = default;

private:
  explicit SpeciesId(std::string text) : text_(std::move(text)) {}

  std::string text_;
};

} // namespace dwe::species
