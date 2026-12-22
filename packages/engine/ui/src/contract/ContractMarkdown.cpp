#include <ContractText.hpp>
#include <UiContractEntry.hpp>

#include <format>
#include <ranges>

namespace dwe::ui {
namespace {

std::string_view valueWord(UiValueKind value) {
  switch (value) {
  case UiValueKind::None:
    return "—";
  case UiValueKind::Boolean:
    return "yes/no";
  case UiValueKind::Number:
    return "number";
  case UiValueKind::Text:
    return "text";
  case UiValueKind::Any:
    return "number or text";
  case UiValueKind::Table:
    return "table";
  }
  return "";
}

// A summary as Markdown text: < and > outside its code spans as entities, so a placeholder such as
// battle.menu.<n>.command reads as text and not as an HTML tag (the docs site's Vue compiler stops
// on one it cannot close).
std::string markdownText(std::string_view text) {
  std::string escaped;
  bool inCode = false;
  for (const char c : text) {
    if (c == '`') {
      inCode = !inCode;
    }
    if (!inCode && c == '<') {
      escaped += "&lt;";
    } else if (!inCode && c == '>') {
      escaped += "&gt;";
    } else {
      escaped += c;
    }
  }
  return escaped;
}

std::string markdownRow(const UiContractEntry& entry) {
  std::string summary = markdownText(entry.summary);
  if (!entry.source.empty()) {
    summary += std::format(" Comes from `{}`.", entry.source);
  }
  return std::format("| `{}{}` | {} | {} | {} |\n", entry.name, entry.signature,
                     contractKindName(entry.kind), valueWord(entry.value), summary);
}

// The namespaces a screen uses, each as code.
std::string usedNames(std::string_view uses) {
  std::string text;
  for (const auto name : std::views::split(uses, std::string_view{", "})) {
    text += std::format("{}`{}`", text.empty() ? "" : ", ", std::string_view{name});
  }
  return text.empty() ? "—" : text;
}

std::string markdownScreens(std::span<const UiContractScreen> screens) {
  if (screens.empty()) {
    return {};
  }
  std::string text = "\n### Screens without entries of their own\n\n"
                     "| Screen | What it shows | What it uses |\n|---|---|---|\n";
  for (const UiContractScreen& screen : screens) {
    text += std::format("| `{}` | {} | {} |\n", screen.name, markdownText(screen.summary),
                        usedNames(screen.uses));
  }
  return text;
}

} // namespace

std::string contractMarkdown(std::span<const UiContractEntry> contract,
                             std::span<const UiContractScreen> screens) {
  std::string text = std::format("\nUI API version: **{}**.\n", contractVersionText());
  text += markdownScreens(screens);
  for (const std::string_view screen : contractScreens(contract)) {
    text += std::format("\n### `{}`\n\n| Name | Kind | Value | What it is |\n|---|---|---|---|\n",
                        screen);
    for (const UiContractEntry& entry : contract) {
      if (entry.screen == screen) {
        text += markdownRow(entry);
      }
    }
  }
  return text + "\n";
}

} // namespace dwe::ui
