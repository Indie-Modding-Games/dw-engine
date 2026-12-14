#include <CoreNumberText.hpp>
#include <LocalizationCatalog.hpp>
#include <TextTable.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <system_error>

namespace dwe::localization {
namespace {

using enum PluralCategory;

constexpr std::int64_t Million = 1'000'000;
constexpr int MaxFractionDigits = 15;

// CLDR's plural operands: n the absolute value, i its whole part, v the count of fraction digits
// written, f those digits as a number and t the same without trailing zeros.
struct Operands {
  double n = 0.0;
  std::int64_t i = 0;
  int v = 0;
  std::int64_t f = 0;
  std::int64_t t = 0;
};

std::optional<Operands> operandsOfDecimal(std::string_view text) {
  if (!text.empty() && (text.front() == '-' || text.front() == '+')) {
    text.remove_prefix(1);
  }
  const std::size_t dot = text.find('.');
  const std::string_view whole = text.substr(0, dot);
  const std::string_view fraction =
      dot == std::string_view::npos ? std::string_view{} : text.substr(dot + 1);
  const auto digits = [](std::string_view part) {
    return std::ranges::all_of(
        part, [](char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; });
  };
  if (whole.empty() || !digits(whole) || !digits(fraction) || fraction.size() > MaxFractionDigits ||
      whole.size() > MaxFractionDigits) {
    return std::nullopt;
  }
  Operands operands;
  std::from_chars(whole.data(), whole.data() + whole.size(), operands.i);
  operands.v = static_cast<int>(fraction.size());
  if (!fraction.empty()) {
    std::from_chars(fraction.data(), fraction.data() + fraction.size(), operands.f);
  }
  operands.t = operands.f;
  while (operands.t != 0 && operands.t % 10 == 0) {
    operands.t /= 10;
  }
  operands.n = static_cast<double>(operands.i) +
               (static_cast<double>(operands.f) / std::pow(10.0, operands.v));
  return operands;
}

Operands operandsOf(double count) {
  const double size = std::abs(count);
  if (!std::isfinite(size)) {
    return {.n = size, .i = 0, .v = 0, .f = 0, .t = 0};
  }
  if (auto operands = operandsOfDecimal(numberText(size))) {
    return *operands;
  }
  return {.n = size, .i = 0, .v = 1, .f = 0, .t = 0};
}

bool between(std::int64_t value, std::int64_t low, std::int64_t high) {
  return value >= low && value <= high;
}

bool millions(const Operands& o) {
  return o.v == 0 && o.i != 0 && o.i % Million == 0;
}

PluralCategory eastSlavic(const Operands& o) {
  if (o.v != 0) {
    return Other;
  }
  if (o.i % 10 == 1 && o.i % 100 != 11) {
    return One;
  }
  if (between(o.i % 10, 2, 4) && !between(o.i % 100, 12, 14)) {
    return Few;
  }
  return Many;
}

PluralCategory polish(const Operands& o) {
  if (o.v != 0) {
    return Other;
  }
  if (o.i == 1) {
    return One;
  }
  if (between(o.i % 10, 2, 4) && !between(o.i % 100, 12, 14)) {
    return Few;
  }
  return Many;
}

PluralCategory serbian(const Operands& o) {
  const bool oneWhole = o.v == 0 && o.i % 10 == 1 && o.i % 100 != 11;
  const bool oneFraction = o.f % 10 == 1 && o.f % 100 != 11;
  if (oneWhole || oneFraction) {
    return One;
  }
  const bool fewWhole = o.v == 0 && between(o.i % 10, 2, 4) && !between(o.i % 100, 12, 14);
  const bool fewFraction = between(o.f % 10, 2, 4) && !between(o.f % 100, 12, 14);
  return fewWhole || fewFraction ? Few : Other;
}

PluralCategory arabic(const Operands& o) {
  const bool whole = o.v == 0 || o.f == 0;
  if (o.n == 0.0) {
    return Zero;
  }
  if (o.n == 1.0) {
    return One;
  }
  if (o.n == 2.0) {
    return Two;
  }
  if (whole && between(o.i % 100, 3, 10)) {
    return Few;
  }
  if (whole && between(o.i % 100, 11, 99)) {
    return Many;
  }
  return Other;
}

PluralCategory filipino(const Operands& o) {
  const auto notFourSixNine = [](std::int64_t digit) {
    return digit != 4 && digit != 6 && digit != 9;
  };
  if ((o.v == 0 && between(o.i, 1, 3)) || (o.v == 0 && notFourSixNine(o.i % 10)) ||
      (o.v != 0 && notFourSixNine(o.f % 10))) {
    return One;
  }
  return Other;
}

// One, with many for whole millions ("un million de jours"): French, Spanish, Italian, Catalan and
// Portuguese.
PluralCategory romance(bool one, const Operands& o) {
  if (one) {
    return One;
  }
  return millions(o) ? Many : Other;
}

enum class Rule : std::uint8_t {
  OneWhole, // one: i = 1 and v = 0
  OneExact, // one: n = 1
  Danish,
  French,
  Portuguese,
  EuropeanPortuguese,
  Spanish,
  Italian,
  EastSlavic,
  Polish,
  Serbian,
  Arabic,
  Filipino,
  NoPlural,
};

struct Language {
  std::string_view code;
  Rule rule;
};

constexpr std::array Languages{
    Language{.code = "en", .rule = Rule::OneWhole},
    Language{.code = "de", .rule = Rule::OneWhole},
    Language{.code = "nl", .rule = Rule::OneWhole},
    Language{.code = "sv", .rule = Rule::OneWhole},
    Language{.code = "fi", .rule = Rule::OneWhole},
    Language{.code = "nb", .rule = Rule::OneExact},
    Language{.code = "no", .rule = Rule::OneExact},
    Language{.code = "el", .rule = Rule::OneExact},
    Language{.code = "tr", .rule = Rule::OneExact},
    Language{.code = "da", .rule = Rule::Danish},
    Language{.code = "fr", .rule = Rule::French},
    Language{.code = "pt_pt", .rule = Rule::EuropeanPortuguese},
    Language{.code = "pt", .rule = Rule::Portuguese},
    Language{.code = "es", .rule = Rule::Spanish},
    Language{.code = "it", .rule = Rule::Italian},
    Language{.code = "ca", .rule = Rule::Italian},
    Language{.code = "ru", .rule = Rule::EastSlavic},
    Language{.code = "uk", .rule = Rule::EastSlavic},
    Language{.code = "be", .rule = Rule::EastSlavic},
    Language{.code = "pl", .rule = Rule::Polish},
    Language{.code = "sr", .rule = Rule::Serbian},
    Language{.code = "hr", .rule = Rule::Serbian},
    Language{.code = "bs", .rule = Rule::Serbian},
    Language{.code = "ar", .rule = Rule::Arabic},
    Language{.code = "fil", .rule = Rule::Filipino},
    Language{.code = "tl", .rule = Rule::Filipino},
    Language{.code = "zh", .rule = Rule::NoPlural},
    Language{.code = "ja", .rule = Rule::NoPlural},
    Language{.code = "ko", .rule = Rule::NoPlural},
    Language{.code = "vi", .rule = Rule::NoPlural},
    Language{.code = "th", .rule = Rule::NoPlural},
    Language{.code = "id", .rule = Rule::NoPlural},
    Language{.code = "ms", .rule = Rule::NoPlural},
};

std::string normalized(std::string_view language) {
  std::string code;
  code.reserve(language.size());
  for (const char c : language) {
    code += c == '-' ? '_' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return code;
}

Rule ruleOf(std::string_view language) {
  const std::string code = normalized(language);
  for (const Language& known : Languages) {
    if (code == known.code) {
      return known.rule;
    }
  }
  const std::string_view base = std::string_view{code}.substr(0, code.find('_'));
  for (const Language& known : Languages) {
    if (base == known.code) {
      return known.rule;
    }
  }
  return Rule::OneWhole;
}

constexpr std::array OneOther{One, Other};
constexpr std::array OneManyOther{One, Many, Other};
constexpr std::array OneFewManyOther{One, Few, Many, Other};
constexpr std::array OneFewOther{One, Few, Other};
constexpr std::array AllSix{Zero, One, Two, Few, Many, Other};
constexpr std::array OnlyOther{Other};

std::span<const PluralCategory> categoriesOf(Rule rule) {
  switch (rule) {
  case Rule::French:
  case Rule::Portuguese:
  case Rule::EuropeanPortuguese:
  case Rule::Spanish:
  case Rule::Italian:
    return OneManyOther;
  case Rule::EastSlavic:
  case Rule::Polish:
    return OneFewManyOther;
  case Rule::Serbian:
    return OneFewOther;
  case Rule::Arabic:
    return AllSix;
  case Rule::NoPlural:
    return OnlyOther;
  case Rule::OneWhole:
  case Rule::OneExact:
  case Rule::Danish:
  case Rule::Filipino:
    break;
  }
  return OneOther;
}

PluralCategory categoryOf(Rule rule, const Operands& o) {
  switch (rule) {
  case Rule::OneWhole:
    return o.i == 1 && o.v == 0 ? One : Other;
  case Rule::OneExact:
    return o.n == 1.0 ? One : Other;
  case Rule::Danish:
    return o.n == 1.0 || (o.t != 0 && (o.i == 0 || o.i == 1)) ? One : Other;
  case Rule::French:
  case Rule::Portuguese:
    return romance(o.i == 0 || o.i == 1, o);
  case Rule::EuropeanPortuguese:
  case Rule::Italian:
    return romance(o.i == 1 && o.v == 0, o);
  case Rule::Spanish:
    return romance(o.n == 1.0, o);
  case Rule::EastSlavic:
    return eastSlavic(o);
  case Rule::Polish:
    return polish(o);
  case Rule::Serbian:
    return serbian(o);
  case Rule::Arabic:
    return arabic(o);
  case Rule::Filipino:
    return filipino(o);
  case Rule::NoPlural:
    break;
  }
  return Other;
}

std::size_t indexIn(std::span<const PluralCategory> categories, PluralCategory category) {
  const auto found = std::ranges::find(categories, category);
  return found == categories.end() ? categories.size() - 1
                                   : static_cast<std::size_t>(found - categories.begin());
}

// The form of `category` among `forms` written for a language with these categories. A text writes
// every category in CLDR's order, or fewer: two forms are one and the rest; three, in a language
// with one, few and many, are those and every other category takes few (Russian fractions, Arabic
// 0, 2 and 100 up).
std::size_t formIndex(std::span<const PluralCategory> categories, PluralCategory category,
                      std::size_t forms) {
  if (forms == categories.size()) {
    return indexIn(categories, category);
  }
  if (forms == 2) {
    return category == One ? 0 : 1;
  }
  if (forms == 3 && std::ranges::contains(categories, One) &&
      std::ranges::contains(categories, Few) && std::ranges::contains(categories, Many)) {
    return category == One ? 0 : category == Many ? 2 : 1;
  }
  return std::min(indexIn(categories, category), forms - 1);
}

} // namespace

PluralCategory pluralCategory(std::string_view language, double count) {
  return categoryOf(ruleOf(language), operandsOf(count));
}

std::span<const PluralCategory> pluralCategories(std::string_view language) {
  return categoriesOf(ruleOf(language));
}

std::string_view pluralWord(const assets::PluralPlaceholder& plural, std::string_view count,
                            std::string_view language) {
  const std::span forms{plural.forms.data(), plural.formCount};
  if (forms.empty()) {
    return {};
  }
  std::optional<Operands> operands = operandsOfDecimal(count);
  if (!operands) {
    double value = 0.0;
    const auto [end, error] = core::fromChars(count.data(), count.data() + count.size(), value);
    if (error != std::errc{} || end != count.data() + count.size()) {
      return forms.back();
    }
    operands = operandsOf(value);
  }
  const Rule rule = ruleOf(language);
  const PluralCategory category = categoryOf(rule, *operands);
  return forms[formIndex(categoriesOf(rule), category, forms.size())];
}

} // namespace dwe::localization
