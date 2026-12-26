#pragma once

#include <ContentId.hpp>
#include <CoreError.hpp>
#include <TextTable.hpp>
#include <VirtualFileSystem.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The player-facing texts in the player's language (apps/docs/architecture/localization.md).
namespace dwe::localization {

// The language a missing text falls back to.
inline constexpr std::string_view FallbackLanguage = assets::ReferenceLanguage;

// The value of a placeholder: Catalog::text writes `value` where the text says {name}.
struct TextArgument {
  std::string_view name;
  std::string value;
};

// A placeholder and its value, both borrowed for the call (Catalog::textBorrowed).
struct TextArgumentView {
  std::string_view name;
  std::string_view value;
};

struct WrittenTexts {
  assets::TextTable missing;   // for the keys no pack has
  assets::TextTable replacing; // in place of the packs' own
};

// Writes texts of a language from its own tables (Catalog::writeTexts).
using TextWriter =
    std::function<WrittenTexts(const assets::TextTable& own, std::string_view language)>;

// Every text of a language, read from the mounted packs: the engine's own
// (localization/<language>/*) and the original's (text/<language>/*). A key the language does not
// have shows in English; a key English does not have either shows as the key itself, so the missing
// text is easy to find.
class Catalog {
public:
  // Reads the tables of a language and of English. Fails when either has no engine tables.
  static core::Result<Catalog> load(const assets::VirtualFileSystem& files,
                                    std::string_view language);

  // Reads the tables of another language. On failure the catalog keeps the language it had.
  core::Result<void> setLanguage(std::string_view language);

  // Adds what `writer` makes to the chosen language and to English, now and at every change of
  // language.
  void writeTexts(TextWriter writer);

  // The language the texts are in, such as "en" or "es".
  [[nodiscard]] const std::string& language() const { return language_; }

  // The languages with engine tables in the packs, sorted: the ones a player can choose.
  [[nodiscard]] std::span<const std::string> languages() const { return languages_; }

  // The text of a key with its placeholders filled in (formatText), in the language or in English:
  // plain text for the UI. A renderer that draws the original's tags itself (colours, waits) reads
  // them with find.
  [[nodiscard]] std::string text(std::string_view key,
                                 std::span<const TextArgument> arguments = {}) const;
  // The same with arguments that borrow their values, so a caller that holds them as views copies
  // none.
  [[nodiscard]] std::string textBorrowed(std::string_view key,
                                         std::span<const TextArgumentView> arguments) const;

  // The text of a key as written in its table, in the language or in English; nothing when neither
  // has it.
  [[nodiscard]] std::optional<std::string_view> find(std::string_view key) const;

  // What the last load found missing in the language, which shows in English instead. Also logged
  // as warnings.
  [[nodiscard]] std::span<const std::string> warnings() const { return warnings_; }

  // Counts the language changes, so a cache of texts knows when to read them again.
  [[nodiscard]] std::uint32_t revision() const { return revision_; }

private:
  Catalog(const assets::VirtualFileSystem& files, std::vector<std::string> languages);

  void addWritten();

  const assets::VirtualFileSystem* files_;
  std::vector<std::string> languages_;
  std::string language_;
  assets::TextTable chosen_;
  assets::TextTable fallback_;
  TextWriter writer_;
  std::vector<std::string> warnings_;
  std::uint32_t revision_ = 0;
};

// Fills the placeholders of a text: {name} becomes the value of the argument of that name,
// {name:one|other} the word that the argument's count takes in the text's language (pluralWord),
// {{ and }} become { and }. The layout tags of the original's text become plain text: {br} and
// {wait} a new line, {color:N} nothing. Any other placeholder without an argument stays as written
// ({digimon:pstat=3}), so it shows where it is missing.
[[nodiscard]] std::string formatText(std::string_view text, std::span<const TextArgument> arguments,
                                     std::string_view language = FallbackLanguage);

// CLDR's plural categories. A plural placeholder writes the forms of its language's categories in
// this order ("{n:dzień|dni|dni}" in Polish: one, few, many), or only two (one and the rest).
enum class PluralCategory : std::uint8_t { Zero, One, Two, Few, Many, Other };
[[nodiscard]] PluralCategory pluralCategory(std::string_view language, double count);
[[nodiscard]] std::span<const PluralCategory> pluralCategories(std::string_view language);

[[nodiscard]] std::string_view pluralWord(const assets::PluralPlaceholder& plural,
                                          std::string_view count,
                                          std::string_view language = FallbackLanguage);

// A number as a placeholder shows it: without decimals when it is whole ("3"), else in its shortest
// form ("0.75").
[[nodiscard]] std::string numberText(double value);

// The languages with engine tables (localization/<language>/) in the packs, sorted: the ones a
// player can choose.
[[nodiscard]] std::vector<std::string> availableLanguages(const assets::VirtualFileSystem& files);

// Makes a catalog the one tr reads, or none with nullptr. The app sets the one it owns once, before
// any code that shows text runs, and clears it before destroying it; code that only shows text uses
// tr instead of passing a catalog.
void useCatalog(const Catalog* catalog);

// The catalog set with useCatalog, or nullptr: for code that follows the language itself (the
// signs painted in a map follow its language and revision).
[[nodiscard]] const Catalog* catalogInUse();

// The text of a key in the player's language (Catalog::text) of the catalog set with useCatalog;
// the key itself when none is set.
[[nodiscard]] std::string tr(std::string_view key, std::span<const TextArgument> arguments = {});

// The key of a string of the original's text: "<source>.<block>.<slot>", the slot zero-padded
// (apps/docs/formats/texts.md).
[[nodiscard]] std::string gameTextKey(std::string_view source, std::string_view block,
                                      std::size_t slot);

// The key of the name the original shows for a map: slot `loadingName` of main.map_names
// (MapEntry::loadingName). Empty when the map has none.
[[nodiscard]] std::string mapNameKey(std::int32_t loadingName);

// The key of a text of an entry a pack adds, such as the name of `mymod:newmon`:
// "<pack>.<block>.<name>", in the pack's own table of the original's kind of text,
// text/<language>/<pack> (apps/docs/architecture/vfs.md).
[[nodiscard]] std::string addedEntryTextKey(const assets::ContentId& id, std::string_view block);

// The key of the name of a map a pack adds (addedEntryTextKey, block map_names).
[[nodiscard]] std::string addedMapNameKey(const assets::ContentId& id);

// The language of the system's locale ("es" for es_ES) when the packs have it, else English.
[[nodiscard]] std::string pickLanguage(std::span<const std::string> available,
                                       std::string_view systemLanguage);

} // namespace dwe::localization
