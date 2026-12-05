#include <FileSystem.hpp>
#include <TextTable.hpp>

#include <algorithm>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "messages.hpp"
#include "text/TextKeys.hpp"

namespace dwe::assets {

namespace {

using text::tableIdText;

constexpr std::string_view PlaceholderListSeparator = ", ";

// The placeholders of a text, or none when it has a brace without its pair (the reader reports
// that).
std::vector<std::string> placeholderSet(std::string_view text) {
  return placeholdersOf(text).value_or(std::vector<std::string>{});
}

std::string placeholderList(const std::string& text) {
  std::string list;
  for (const std::string& placeholder : placeholderSet(text)) {
    list += list.empty() ? placeholder : std::format("{}{}", PlaceholderListSeparator, placeholder);
  }
  return list;
}

// A table of the stack that parsed.
struct LoadedTable {
  AssetId id;
  std::string file;
  TextTable texts;
};

std::map<TextTableName, LoadedTable> loadTables(const VirtualFileSystem& fileSystem) {
  std::map<TextTableName, LoadedTable> tables;
  for (const AssetId& id : fileSystem.ids()) {
    std::optional<TextTableName> name = textTableOf(id);
    if (!name) {
      continue;
    }
    auto texts = readTextTable(fileSystem, id, *name);
    if (!texts) {
      continue;
    }
    tables.emplace(std::move(*name), LoadedTable{.id = id,
                                                 .file = pathText(fileSystem.resolve(id)->file),
                                                 .texts = std::move(*texts)});
  }
  return tables;
}

std::string describe(const TranslationProblem& problem, const TextTable& reference,
                     const TextTable& translation) {
  switch (problem.kind) {
  case TranslationProblem::Kind::MissingKey:
    return std::format(messages::MissingKey, problem.key, ReferenceLanguage);
  case TranslationProblem::Kind::ExtraKey:
    return std::format(messages::ExtraKey, problem.key, ReferenceLanguage);
  case TranslationProblem::Kind::PlaceholderMismatch:
    break;
  }
  return std::format(messages::PlaceholderMismatch, problem.key,
                     placeholderList(translation.find(problem.key)->second), ReferenceLanguage,
                     placeholderList(reference.find(problem.key)->second));
}

class TranslationCheck {
public:
  explicit TranslationCheck(const VirtualFileSystem& fileSystem) : tables_{loadTables(fileSystem)} {
    // A language with only language.yaml is a stub: its other texts show in English.
    for (const auto& [name, table] : tables_) {
      if (name.kind == TextTableKind::Engine && name.name != "language") {
        engineLanguages_.insert(name.language);
      }
    }
  }

  std::vector<ContentProblem> run() {
    for (const auto& [name, table] : tables_) {
      if (name.language == ReferenceLanguage) {
        checkTranslated(name, table);
      } else {
        checkAgainstReference(name, table);
      }
      checkUniqueKeys(name, table);
    }
    return std::move(problems_);
  }

private:
  void add(const LoadedTable& table, std::string message) {
    problems_.push_back(
        ContentProblem{.id = table.id, .file = table.file, .message = std::move(message)});
  }

  // An engine table of the reference must be in every language with engine tables.
  void checkTranslated(const TextTableName& name, const LoadedTable& table) {
    if (name.kind != TextTableKind::Engine) {
      return;
    }
    for (const std::string& language : engineLanguages_) {
      const TextTableName translated{.kind = name.kind, .language = language, .name = name.name};
      if (language != ReferenceLanguage && !tables_.contains(translated)) {
        add(table, std::format(messages::MissingTable, language, tableIdText(translated),
                               table.texts.size(), ReferenceLanguage));
      }
    }
  }

  void checkAgainstReference(const TextTableName& name, const LoadedTable& table) {
    const TextTableName referenceName{
        .kind = name.kind, .language = std::string{ReferenceLanguage}, .name = name.name};
    const auto reference = tables_.find(referenceName);
    if (reference == tables_.end()) {
      add(table,
          std::format(messages::NoReferenceTable, ReferenceLanguage, tableIdText(referenceName)));
      return;
    }
    for (const TranslationProblem& problem :
         compareTranslation(reference->second.texts, table.texts)) {
      // A translation of the original's text may leave strings out: they show in the reference
      // language.
      if (name.kind == TextTableKind::Game &&
          problem.kind == TranslationProblem::Kind::MissingKey) {
        continue;
      }
      add(table, describe(problem, reference->second.texts, table.texts));
    }
  }

  void checkUniqueKeys(const TextTableName& name, const LoadedTable& table) {
    auto& owners = keyOwners_[name.language];
    for (const auto& [key, text] : table.texts) {
      const auto [owner, added] = owners.try_emplace(key, table.id.str());
      if (!added) {
        add(table, std::format(messages::KeyInTwoTables, key, owner->second));
      }
    }
  }

  std::map<TextTableName, LoadedTable> tables_;
  std::set<std::string, std::less<>> engineLanguages_;
  // Per language, the table that has each key.
  std::map<std::string, std::map<std::string, std::string, std::less<>>, std::less<>> keyOwners_;
  std::vector<ContentProblem> problems_;
};

} // namespace

std::vector<TranslationProblem> compareTranslation(const TextTable& reference,
                                                   const TextTable& translation) {
  std::vector<TranslationProblem> problems;
  for (const auto& [key, text] : reference) {
    const auto translated = translation.find(key);
    if (translated == translation.end()) {
      problems.push_back({.kind = TranslationProblem::Kind::MissingKey, .key = key});
    } else if (placeholderSet(text) != placeholderSet(translated->second)) {
      problems.push_back({.kind = TranslationProblem::Kind::PlaceholderMismatch, .key = key});
    }
  }
  for (const auto& [key, text] : translation) {
    if (!reference.contains(key)) {
      problems.push_back({.kind = TranslationProblem::Kind::ExtraKey, .key = key});
    }
  }
  std::ranges::stable_sort(problems, {}, &TranslationProblem::key);
  return problems;
}

std::vector<ContentProblem> checkTranslations(const VirtualFileSystem& fileSystem) {
  return TranslationCheck{fileSystem}.run();
}

} // namespace dwe::assets
