#include "texts.hpp"

#include <dwe/core/message.hpp>

#include "first_run_constants.hpp"
#include "text_tables.hpp"

namespace dwe::app::first_run {
namespace {

std::string fullKey(std::string_view key) {
  return core::formatMessage(TextKeyTemplate, TextTable, key);
}

} // namespace

void Texts::load(std::string_view language) {
  language_ = language;
  texts_ = readTextTable(language, TextTable);
  fallback_ = language != assets::ReferenceLanguage
                  ? readTextTable(assets::ReferenceLanguage, TextTable)
                  : texts_;
}

std::optional<std::string>
Texts::find(std::string_view key, std::span<const localization::TextArgument> arguments) const {
  const std::string full = fullKey(key);
  for (const assets::TextTable* table : {&texts_, &fallback_}) {
    if (const auto found = table->find(full); found != table->end()) {
      return localization::formatText(found->second, arguments,
                                      table == &texts_ ? std::string_view{language_}
                                                       : assets::ReferenceLanguage);
    }
  }
  return std::nullopt;
}

std::string Texts::operator()(std::string_view key,
                              std::span<const localization::TextArgument> arguments) const {
  return find(key, arguments).value_or(fullKey(key));
}

} // namespace dwe::app::first_run
