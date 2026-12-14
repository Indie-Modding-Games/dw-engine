#include <LocalizationCatalog.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <string>
#include <string_view>

namespace {

using dwe::localization::formatText;
using dwe::localization::pluralCategories;
using dwe::localization::PluralCategory;
using dwe::localization::pluralCategory;
using dwe::localization::TextArgument;

std::string worded(std::string_view text, std::string_view count, std::string_view language) {
  return formatText(text, std::array{TextArgument{.name = "n", .value = std::string{count}}},
                    language);
}

TEST_CASE("Polish counts one, few and many") {
  const std::string_view cards = "{n:karta|karty|kart}";
  CHECK(worded(cards, "1", "pl") == "karta");
  CHECK(worded(cards, "2", "pl") == "karty");
  CHECK(worded(cards, "4", "pl") == "karty");
  CHECK(worded(cards, "5", "pl") == "kart");
  CHECK(worded(cards, "12", "pl") == "kart");
  CHECK(worded(cards, "21", "pl") == "kart");
  CHECK(worded(cards, "22", "pl") == "karty");
  CHECK(worded(cards, "0", "pl") == "kart");
  CHECK(worded(cards, "1.5", "pl") == "karty");
  CHECK(pluralCategory("pl", 1.5) == PluralCategory::Other);
}

TEST_CASE("Ukrainian follows Russian") {
  const std::string_view days = "{n:день|дні|днів}";
  CHECK(worded(days, "1", "uk") == "день");
  CHECK(worded(days, "21", "uk") == "день");
  CHECK(worded(days, "3", "uk") == "дні");
  CHECK(worded(days, "11", "uk") == "днів");
  CHECK(worded(days, "25", "uk") == "днів");
}

TEST_CASE("Serbian has one, few and other, fractions too") {
  const std::string_view days = "{n:dan|dana|dana}";
  CHECK(pluralCategory("sr", 1) == PluralCategory::One);
  CHECK(pluralCategory("sr", 21) == PluralCategory::One);
  CHECK(pluralCategory("sr", 11) == PluralCategory::Other);
  CHECK(pluralCategory("sr", 3) == PluralCategory::Few);
  CHECK(pluralCategory("sr", 13) == PluralCategory::Other);
  CHECK(pluralCategory("sr", 0.1) == PluralCategory::One);
  CHECK(pluralCategory("sr", 0.2) == PluralCategory::Few);
  CHECK(worded("{n:a|b|c}", "5", "sr") == "c");
  CHECK(worded(days, "2", "sr") == "dana");
}

TEST_CASE("Arabic has all six categories") {
  const std::string_view text = "{n:zero|one|two|few|many|other}";
  CHECK(worded(text, "0", "ar") == "zero");
  CHECK(worded(text, "1", "ar") == "one");
  CHECK(worded(text, "2", "ar") == "two");
  CHECK(worded(text, "3", "ar") == "few");
  CHECK(worded(text, "10", "ar") == "few");
  CHECK(worded(text, "103", "ar") == "few");
  CHECK(worded(text, "11", "ar") == "many");
  CHECK(worded(text, "99", "ar") == "many");
  CHECK(worded(text, "100", "ar") == "other");
  CHECK(worded(text, "102", "ar") == "other");
  CHECK(worded(text, "2.5", "ar") == "other");
  CHECK(worded("{n:a|b}", "1", "ar") == "a");
  const std::string_view days = "{n:يوم|أيام|يومًا}";
  CHECK(worded(days, "1", "ar") == "يوم");
  CHECK(worded(days, "2", "ar") == "أيام");
  CHECK(worded(days, "5", "ar") == "أيام");
  CHECK(worded(days, "0", "ar") == "أيام");
  CHECK(worded(days, "15", "ar") == "يومًا");
  CHECK(worded(days, "100", "ar") == "أيام");
  CHECK(worded(days, "111", "ar") == "يومًا");
  CHECK(worded("{n:a|b}", "5", "ar") == "b");
}

TEST_CASE("the Romance languages have a many for whole millions") {
  CHECK(pluralCategory("fr", 1000000) == PluralCategory::Many);
  CHECK(pluralCategory("es", 2000000) == PluralCategory::Many);
  CHECK(pluralCategory("it", 1) == PluralCategory::One);
  CHECK(pluralCategory("ca", 1.5) == PluralCategory::Other);
  CHECK(worded("{n:jour|jours}", "1000000", "fr") == "jours");
  CHECK(worded("{n:un|many|other}", "1000000", "fr") == "many");
}

TEST_CASE("Brazilian and European Portuguese differ on zero") {
  CHECK(pluralCategory("pt", 0) == PluralCategory::One);
  CHECK(pluralCategory("pt_pt", 0) == PluralCategory::Other);
  CHECK(pluralCategory("pt-PT", 1) == PluralCategory::One);
  CHECK(worded("{n:dia|dias}", "0", "pt_pt") == "dias");
}

TEST_CASE("Filipino is one but for the numbers ending in 4, 6 and 9") {
  CHECK(pluralCategory("fil", 1) == PluralCategory::One);
  CHECK(pluralCategory("fil", 5) == PluralCategory::One);
  CHECK(pluralCategory("fil", 4) == PluralCategory::Other);
  CHECK(pluralCategory("fil", 16) == PluralCategory::Other);
  CHECK(pluralCategory("fil", 19) == PluralCategory::Other);
}

TEST_CASE("Danish, Turkish, Greek and the Germanic languages") {
  CHECK(pluralCategory("da", 0.5) == PluralCategory::One);
  CHECK(pluralCategory("da", 2) == PluralCategory::Other);
  CHECK(pluralCategory("tr", 1) == PluralCategory::One);
  CHECK(pluralCategory("el", 2) == PluralCategory::Other);
  CHECK(pluralCategory("nb", 1) == PluralCategory::One);
  CHECK(pluralCategory("sv", 1.5) == PluralCategory::Other);
  CHECK(worded("{n:dag|dagen}", "1", "nl") == "dag");
  CHECK(worded("{n:päivä|päivää}", "3", "fi") == "päivää");
}

TEST_CASE("the languages without plurals take the last form") {
  for (const std::string_view language : {"zh", "zh_hant", "ja", "ko", "vi", "th", "id", "ms"}) {
    CAPTURE(language);
    CHECK(pluralCategory(language, 1) == PluralCategory::Other);
    CHECK(pluralCategories(language).size() == 1);
    CHECK(worded("{n:a|b}", "1", language) == "b");
  }
}

TEST_CASE("every language of the game knows its categories") {
  for (const std::string_view language :
       {"en",    "es", "pt",      "fr", "de", "ru", "zh", "ko", "ja", "it",
        "ca",    "id", "zh_hant", "pl", "nl", "tr", "uk", "vi", "ms", "fil",
        "pt_pt", "sv", "da",      "nb", "fi", "el", "sr", "th", "ar"}) {
    CAPTURE(language);
    const auto categories = pluralCategories(language);
    REQUIRE_FALSE(categories.empty());
    CHECK(categories.back() == PluralCategory::Other);
    for (const double count : {0.0, 1.0, 2.0, 5.0, 11.0, 21.0, 1.5}) {
      CHECK(std::ranges::contains(categories, pluralCategory(language, count)));
    }
  }
}

} // namespace
