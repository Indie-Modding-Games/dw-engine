#include <SpeciesId.hpp>
#include <dwe/assets/content_id.hpp>
#include <dwe/assets/digimon_table.hpp>

#include <algorithm>
#include <format>

namespace dwe::species {

namespace {

bool isNameCharacter(char c) {
  return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
}

bool isPart(std::string_view part) {
  return !part.empty() && part.size() <= assets::MaxContentNameLength &&
         std::ranges::all_of(part, isNameCharacter);
}

} // namespace

core::Result<SpeciesId> SpeciesId::parse(std::string_view text) {
  const std::size_t separator = text.find(SpeciesIdSeparator);
  const bool valid = separator == std::string_view::npos
                         ? isPart(text)
                         : isPart(text.substr(0, separator)) && isPart(text.substr(separator + 1));
  if (!valid) {
    return core::fail(std::format(
        "species id '{}': write it author.name (a disc species: name), each part lowercase "
        "letters, digits and _",
        text));
  }
  return SpeciesId{std::string{text}};
}

std::optional<SpeciesId> SpeciesId::fromContentId(std::string_view contentId) {
  const std::size_t separator = contentId.find(assets::ContentNamespaceSeparator);
  if (separator == std::string_view::npos) {
    return std::nullopt;
  }
  auto id = parse(std::format("{}{}{}", contentId.substr(0, separator), SpeciesIdSeparator,
                              contentId.substr(separator + 1)));
  return id ? std::optional{*id} : std::nullopt;
}

bool SpeciesId::isOriginal() const {
  return text_.find(SpeciesIdSeparator) == std::string::npos;
}

std::string_view SpeciesId::author() const {
  return isOriginal() ? std::string_view{}
                      : std::string_view{text_}.substr(0, text_.find(SpeciesIdSeparator));
}

std::string_view SpeciesId::name() const {
  return isOriginal() ? std::string_view{text_}
                      : std::string_view{text_}.substr(text_.find(SpeciesIdSeparator) + 1);
}

std::string SpeciesId::contentId() const {
  return isOriginal() ? text_
                      : std::format("{}{}{}", author(), assets::ContentNamespaceSeparator, name());
}

std::string SpeciesId::assetFolder() const {
  return isOriginal() ? std::format("{}/{}", assets::SpeciesFolder, name())
                      : std::format("{}/{}/{}", assets::SpeciesFolder, author(), name());
}

} // namespace dwe::species
