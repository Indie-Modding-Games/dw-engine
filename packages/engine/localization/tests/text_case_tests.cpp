#include <LocalizationTextCase.hpp>

#include <doctest/doctest.h>

#include <string>

namespace {

using dwe::localization::lowerCase;
using dwe::localization::upperCase;

TEST_CASE("capitals of the Latin, Greek and Cyrillic alphabets") {
  CHECK(upperCase("press start") == "PRESS START");
  CHECK(upperCase("español, português, français") == "ESPAÑOL, PORTUGUÊS, FRANÇAIS");
  CHECK(upperCase("straße") == "STRASSE");
  CHECK(upperCase("łódź, čeština, ğ, ő") == "ŁÓDŹ, ČEŠTINA, Ğ, Ő");
  CHECK(upperCase("ÿ") == "Ÿ");
  CHECK(upperCase("русский, ёж, їжак") == "РУССКИЙ, ЁЖ, ЇЖАК");
  CHECK(upperCase("ελληνικά, ς") == "ΕΛΛΗΝΙΚΑ, Σ");
}

TEST_CASE("small letters are the capitals' mirror") {
  CHECK(lowerCase("PRESS START") == "press start");
  CHECK(lowerCase("ESPAÑOL, PORTUGUÊS") == "español, português");
  CHECK(lowerCase("ŁÓDŹ, ČEŠTINA") == "łódź, čeština");
  CHECK(lowerCase("РУССКИЙ, ЁЖ") == "русский, ёж");
  CHECK(lowerCase("Ÿ") == "ÿ");
}

TEST_CASE("characters without case and broken bytes stay as they are") {
  CHECK(upperCase("简体中文 日本語 한국어 ①") == "简体中文 日本語 한국어 ①");
  const std::string broken = std::string{"a\xff"} + "b\xc3";
  CHECK(upperCase(broken) == std::string{"A\xff"} + "B\xc3");
}

} // namespace

namespace {

TEST_CASE("Turkish capitals keep the dot of i and small letters the dotless ı") {
  CHECK(upperCase("istanbul, ılık", "tr") == "İSTANBUL, ILIK");
  CHECK(upperCase("istanbul") == "ISTANBUL");
  CHECK(lowerCase("ISTANBUL İZMİR", "tr") == "ıstanbul izmir");
  CHECK(lowerCase("İZMİR") == "izmir");
  CHECK(upperCase("şeker, ğ, ç, ö, ü", "tr") == "ŞEKER, Ğ, Ç, Ö, Ü");
}

TEST_CASE("Greek capitals drop their accents") {
  CHECK(upperCase("ελληνικά", "el") == "ΕΛΛΗΝΙΚΑ");
  CHECK(upperCase("Άλμα, ώρα, όνομα") == "ΑΛΜΑ, ΩΡΑ, ΟΝΟΜΑ");
  CHECK(upperCase("ρολόι, Μαΐου, ΐ") == "ΡΟΛΟΪ, ΜΑΪΟΥ, Ϊ");
  CHECK(upperCase("ένα") == "ΕΝΑ");
  CHECK(lowerCase("ΟΔΟΣ ΣΑΣ") == "οδος σας");
  CHECK(lowerCase("ΟΔΟΣ, ΣΑΣ.", "el") == "οδος, σας.");
}

TEST_CASE("Vietnamese, Polish, Serbian and Ukrainian letters change case") {
  CHECK(upperCase("tiếng việt: ơ ư đ ạ ỹ") == "TIẾNG VIỆT: Ơ Ư Đ Ạ Ỹ");
  CHECK(lowerCase("TIẾNG VIỆT: Ơ Ư") == "tiếng việt: ơ ư");
  CHECK(upperCase("zażółć gęślą jaźń") == "ZAŻÓŁĆ GĘŚLĄ JAŹŃ");
  CHECK(upperCase("ђак љубав његов ћерка џеп") == "ЂАК ЉУБАВ ЊЕГОВ ЋЕРКА ЏЕП");
  CHECK(upperCase("ґанок їжак євген") == "ҐАНОК ЇЖАК ЄВГЕН");
  CHECK(upperCase("bahasa melayu, filipino, ñ") == "BAHASA MELAYU, FILIPINO, Ñ");
}

TEST_CASE("Thai and Arabic have no case") {
  CHECK(upperCase("ภาษาไทย") == "ภาษาไทย");
  CHECK(upperCase("العربية") == "العربية");
}

} // namespace
