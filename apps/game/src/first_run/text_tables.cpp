#include "text_tables.hpp"

#include <dwe/content/team_packs.hpp>
#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>

#include <format>
#include <set>
#include <string>
#include <utility>

#include "first_run_constants.hpp"
#include "first_run_messages.hpp"

namespace dwe::app::first_run {
namespace {

std::set<std::string> languageCodes() {
  std::set<std::string> codes{std::string{assets::ReferenceLanguage}};
  const auto files =
      content::listTeamPackFiles(content::teamPacksFolder(), GamePack, assets::EngineTextFolder);
  if (!files) {
    core::logWarning("{}", core::formatMessage(messages::NoLanguageList, files.error().message));
    return codes;
  }
  const std::string table = core::formatMessage(LanguageTableSuffixTemplate, LanguageTable);
  for (const std::string& file : *files) {
    const std::size_t slash = file.find('/');
    if (slash != std::string::npos && file.substr(slash) == table) {
      codes.insert(file.substr(0, slash));
    }
  }
  return codes;
}

} // namespace

assets::TextTable readTextTable(std::string_view language, std::string_view name) {
  const std::string file =
      core::formatMessage(TextTableFileTemplate, assets::EngineTextFolder, language, name);
  const auto bytes = content::readTeamPackFile(content::teamPacksFolder(), GamePack, file);
  if (!bytes) {
    core::logWarning("{}", core::formatMessage(messages::FileProblem, file, bytes.error().message));
    return {};
  }
  auto table = assets::parseTextTable(
      {.kind = assets::TextTableKind::Engine,
       .language = std::string{language},
       .name = std::string{name}},
      std::string_view{reinterpret_cast<const char*>(bytes->data()), bytes->size()});
  if (!table) {
    core::logWarning("{}", core::formatMessage(messages::FileProblem, file, table.error().message));
    return {};
  }
  return std::move(*table);
}

std::vector<LanguageChoice> languageChoices() {
  std::vector<LanguageChoice> choices;
  for (const std::string& code : languageCodes()) {
    const assets::TextTable names = readTextTable(code, LanguageTable);
    const auto found = names.find(LanguageNameKey);
    choices.push_back({.code = code, .name = found != names.end() ? found->second : code});
  }
  return choices;
}

} // namespace dwe::app::first_run
