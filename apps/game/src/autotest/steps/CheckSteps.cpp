#include <CoreLog.hpp>

#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "autotest/StepNames.hpp"
#include "autotest/steps/Steps.hpp"

namespace dwe::app {
namespace {

using Rect = ui::Ui::Rect;

struct Overlaps {
  std::size_t count = 0;
  // The first pair found, with count above zero.
  Rect rect;
  Rect other;
};

bool intersects(const Rect& rect, const Rect& other) {
  return rect.left < other.right && other.left < rect.right && rect.top < other.bottom &&
         other.top < rect.bottom;
}

Overlaps overlapsOf(const std::vector<Rect>& mine, const std::vector<Rect>& others) {
  Overlaps overlaps;
  for (const Rect& rect : mine) {
    for (const Rect& other : others) {
      if (!intersects(rect, other)) {
        continue;
      }
      if (overlaps.count == 0) {
        overlaps.rect = rect;
        overlaps.other = other;
      }
      ++overlaps.count;
    }
  }
  return overlaps;
}

void reportOverlaps(const StepContext& context, const Overlaps& overlaps) {
  const Rect& rect = overlaps.rect;
  const Rect& other = overlaps.other;
  core::logError("autotest: step {}: {} lies over another document {} time(s), first ({:.0f}, "
                 "{:.0f})-({:.0f}, {:.0f}) over ({:.0f}, {:.0f})-({:.0f}, {:.0f})",
                 context.index + 1, context.step.text, overlaps.count, rect.left, rect.top,
                 rect.right, rect.bottom, other.left, other.top, other.right, other.bottom);
  context.log.textCheckFailed(
      std::format("step {}: {} lies over another document", context.index + 1, context.step.text));
}

bool timedOut(const StepContext& context) {
  return context.now - context.progress.start >= context.step.timeout;
}

} // namespace

bool runExpectSetting(const StepContext& context) {
  return context.setting(context.step.name) == context.step.text;
}

bool runExpectRange(const StepContext& context) {
  return inRange(context.setting(context.step.name), context.step.range);
}

bool runRemember(const StepContext& context) {
  context.remembered.settings.insert_or_assign(context.step.name,
                                               context.setting(context.step.name));
  return true;
}

bool runShow(const StepContext& context) {
  if (context.host.ui == nullptr) {
    context.fail("show: no UI");
    return false;
  }
  context.host.ui->show(context.step.text);
  return true;
}

bool runExpectChange(const StepContext& context) {
  const auto remembered = context.remembered.settings.find(context.step.name);
  if (remembered == context.remembered.settings.end()) {
    context.fail(std::format("{} was not remembered", context.step.name));
    return false;
  }
  return movedAsAsked(remembered->second, context.setting(context.step.name), context.step.text);
}

bool runTextFit(const StepContext& context) {
  if (context.host.ui == nullptr) {
    context.fail("the game has no UI");
    return false;
  }
  std::vector<ui::Ui::TextOverflow> overflows = context.host.ui->overflowingTexts();
  std::erase_if(overflows, [&context](const ui::Ui::TextOverflow& overflow) {
    return context.step.text != AllDocuments && overflow.document != context.step.text;
  });
  if (overflows.empty()) {
    return true;
  }
  if (!timedOut(context)) {
    return false;
  }
  reportTextOverflows(context, std::move(overflows));
  return true;
}

bool runClear(const StepContext& context) {
  const ui::Ui* ui = context.host.ui;
  if (ui == nullptr) {
    context.fail("the game has no UI");
    return false;
  }
  // "document" or "document#element": one part of a document, checked against the rest of it too.
  const std::string_view text = context.step.text;
  const std::size_t hash = text.find('#');
  const std::string_view document = text.substr(0, hash);
  const std::string_view element = hash == std::string_view::npos ? "" : text.substr(hash + 1);
  if (!ui->isVisible(document)) {
    context.fail(std::format("{} is not shown", document));
    return false;
  }
  const std::vector<Rect> mine =
      element.empty() ? ui->drawnRectsIn(document) : ui->drawnRectsOf(document, element);
  if (!element.empty() && mine.empty()) {
    if (timedOut(context)) {
      context.fail(std::format("{} is not shown", text));
    }
    return false;
  }
  const Overlaps overlaps = overlapsOf(
      mine, element.empty() ? ui->drawnRects(document) : ui->drawnRectsAround(document, element));
  if (overlaps.count == 0) {
    return true;
  }
  if (!timedOut(context)) {
    return false;
  }
  reportOverlaps(context, overlaps);
  return true;
}

void reportTextOverflows(const StepContext& context, std::vector<ui::Ui::TextOverflow> overflows) {
  if (overflows.empty()) {
    return;
  }
  for (const ui::Ui::TextOverflow& overflow : overflows) {
    core::logError("autotest: step {}: in {}, '{}' ({}) is {} by {:.1f} dp", context.index + 1,
                   overflow.document, overflow.text, overflow.element, overflow.box,
                   overflow.overflow);
  }
  const ui::Ui::TextOverflow& first = overflows.front();
  context.log.textCheckFailed(std::format("step {}: {} text(s) do not fit, as '{}' in {}",
                                          context.index + 1, overflows.size(), first.text,
                                          first.document));
}

} // namespace dwe::app
