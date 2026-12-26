#include <UiConstants.hpp>
#include <UiPromptGlyph.hpp>

#include <RmlUi/Core/Box.h>
#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/ElementUtilities.h>
#include <RmlUi/Core/StringUtilities.h>

#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "BackendMessages.hpp"
#include "scripting/LuaChecks.hpp"
#include "scripting/LuaPush.hpp"
#include "scripting/UiApiBindings.hpp"

namespace dwe::ui::scripting {
namespace {

// Takes the last glyph's classes off an element and puts on this one's.
void setPromptClasses(Rml::Element& element, const PromptGlyph& glyph) {
  std::vector<std::string> stale;
  const std::string classes = element.GetClassNames();
  std::string_view names = classes;
  while (!names.empty()) {
    const std::size_t space = names.find(' ');
    const std::string_view name = names.substr(0, space);
    if (isPromptClass(name)) {
      stale.emplace_back(name);
    }
    names = space == std::string_view::npos ? std::string_view{} : names.substr(space + 1);
  }
  for (const std::string& name : stale) {
    element.SetClass(name, false);
  }
  for (const std::string& name : promptClasses(glyph)) {
    element.SetClass(name, true);
  }
}

PromptGlyph glyphOf(const ScriptHost& host, std::string_view action) {
  return host.glyph ? host.glyph(action) : PromptGlyph{};
}

bool isValid(const LuaElement& self) {
  return static_cast<bool>(self.element);
}

sol::stack_object elementId(const LuaElement& self, sol::this_state lua) {
  return result(lua, [&] { return self.element ? self.element->GetId() : std::string{}; });
}

sol::stack_object child(const LuaElement& self, std::string_view id, sol::this_state lua) {
  checkName(lua, id);
  return result(lua, [&] {
    Rml::Element* found = self.element ? self.element->GetElementById(Rml::String{id}) : nullptr;
    return LuaElement{found != nullptr ? found->GetObserverPtr()
                                       : Rml::ObserverPtr<Rml::Element>{}};
  });
}

void setText(const LuaElement& self, std::string_view text, sol::this_state lua) {
  checkText(lua, text);
  if (self.element) {
    self.element->SetInnerRML(Rml::StringUtilities::EncodeRml(Rml::String{text}));
  }
}

// element:set_prompt(action, icon): the element becomes the glyph of the control that triggers the
// action on the device in use (prompts.hpp: promptClasses, promptMarkup); with icon, also the
// classic box's animated drawings.
void setPrompt(const ScriptHost& host, const LuaElement& self, std::string_view action,
               sol::optional<bool> icon, sol::this_state lua) {
  checkName(lua, action);
  if (!self.element) {
    return;
  }
  const PromptGlyph glyph = glyphOf(host, action);
  setPromptClasses(*self.element.get(), glyph);
  // The action stays on the element: the touch controls read which actions the open menu shows
  // (Ui::promptActions).
  self.element->SetAttribute(Rml::String{PromptActionAttribute}, Rml::String{action});
  self.element->SetAttribute(Rml::String{PromptSymbolAttribute}, Rml::String{glyph.symbol});
  self.element->SetInnerRML(promptMarkup(glyph, icon.value_or(false), self.element->GetId()));
}

// element:set_prompt_text(text, original): the text with its {prompt:<action>} markers drawn as
// glyphs; with original, a text of the original game, also its button characters.
void setPromptText(const ScriptHost& host, const LuaElement& self, std::string_view text,
                   sol::optional<bool> original, sol::this_state lua) {
  checkText(lua, text);
  if (!self.element) {
    return;
  }
  self.element->SetInnerRML(
      promptText(text, original.value_or(false),
                 [&host](std::string_view action) { return glyphOf(host, action); }));
}

sol::stack_object innerText(const LuaElement& self, sol::this_state lua) {
  return result(lua, [&] { return self.element ? self.element->GetInnerRML() : std::string{}; });
}

void setClass(const LuaElement& self, std::string_view name, bool on, sol::this_state lua) {
  checkName(lua, name);
  if (self.element) {
    self.element->SetClass(Rml::String{name}, on);
  }
}

bool hasClass(const LuaElement& self, std::string_view name, sol::this_state lua) {
  checkName(lua, name);
  return self.element && self.element->IsClassSet(Rml::String{name});
}

sol::stack_object attribute(const LuaElement& self, std::string_view name, sol::this_state lua) {
  checkName(lua, name);
  return result(lua, [&]() -> std::optional<std::string> {
    const Rml::String key{name};
    if (!self.element || self.element->GetAttribute(key) == nullptr) {
      return std::nullopt;
    }
    return self.element->GetAttribute<Rml::String>(key, "");
  });
}

void setAttribute(const LuaElement& self, std::string_view name, std::string_view value,
                  sol::this_state lua) {
  checkName(lua, name);
  checkText(lua, value);
  // A listener made from a script's text would run code that no document brought, past the trust.
  if (isEventAttribute(name)) {
    raise(lua, messages::EventAttributeFromScript);
  }
  if (self.element) {
    self.element->SetAttribute(Rml::String{name}, Rml::String{value});
  }
}

void setProperty(const LuaElement& self, std::string_view name, std::string_view value,
                 sol::this_state lua) {
  checkName(lua, name);
  checkText(lua, value);
  if (self.element) {
    self.element->SetProperty(Rml::String{name}, Rml::String{value});
  }
}

// Takes back a property set_property wrote: the style sheet's value applies again.
void removeProperty(const LuaElement& self, std::string_view name, sol::this_state lua) {
  checkName(lua, name);
  if (self.element) {
    self.element->RemoveProperty(Rml::String{name});
  }
}

// The element's border box in dp from its document's top left corner: left, top, width, height
// (for a box that grows from another element, as the original's). A document that fills the window
// starts at the window's corner; the DS format puts a menu's in the lower half, and its scripts
// still lay out as if the document were the window.
std::tuple<double, double, double, double> rect(const LuaElement& self) {
  if (!self.element) {
    return std::make_tuple(0.0, 0.0, 0.0, 0.0);
  }
  const Rml::Context* context = self.element->GetContext();
  const float ratio = context != nullptr ? context->GetDensityIndependentPixelRatio() : 1.0F;
  Rml::Vector2f at = self.element->GetAbsoluteOffset(Rml::BoxArea::Border);
  if (Rml::ElementDocument* owner = self.element->GetOwnerDocument()) {
    at -= owner->GetAbsoluteOffset(Rml::BoxArea::Border);
  }
  const Rml::Vector2f size = self.element->GetBox().GetSize(Rml::BoxArea::Border);
  return std::make_tuple(static_cast<double>(at.x / ratio), static_cast<double>(at.y / ratio),
                         static_cast<double>(size.x / ratio), static_cast<double>(size.y / ratio));
}

// The window's pixels in one dp where the element is drawn, to put a box on whole pixels.
double pixelRatio(const LuaElement& self) {
  const Rml::Context* context = self.element ? self.element->GetContext() : nullptr;
  return context != nullptr ? static_cast<double>(context->GetDensityIndependentPixelRatio()) : 1.0;
}

// How wide a text would be in the element's font, in letters' sizes (em), to find room for it
// before it is written.
double textWidth(const LuaElement& self, std::string_view text, sol::this_state lua) {
  checkText(lua, text);
  if (!self.element) {
    return 0.0;
  }
  const float size = self.element->GetComputedValues().font_size();
  const int width = Rml::ElementUtilities::GetStringWidth(self.element.get(), Rml::String{text});
  return size > 0.0F ? static_cast<double>(width) / static_cast<double>(size) : 0.0;
}

void focus(const LuaElement& self) {
  if (self.element) {
    self.element->Focus(true);
  }
}

bool hasFocus(const LuaElement& self) {
  Rml::Context* context = self.element ? self.element->GetContext() : nullptr;
  return context != nullptr && context->GetFocusElement() == self.element.get();
}

void click(const LuaElement& self) {
  if (self.element) {
    self.element->Click();
  }
}

// Scrolls a list back to its top (a list filled anew, whose first row takes the focus).
void scrollToTop(const LuaElement& self) {
  if (self.element) {
    self.element->SetScrollTop(0.0F);
  }
}

} // namespace

void bindElementType(sol::state& state, const ScriptHost& host) {
  const ScriptHost* prompts = &host;
  const auto setPromptOf = [prompts](const LuaElement& self, std::string_view action,
                                     sol::optional<bool> icon, sol::this_state lua) {
    setPrompt(*prompts, self, action, icon, lua);
  };
  const auto setPromptTextOf = [prompts](const LuaElement& self, std::string_view text,
                                         sol::optional<bool> original, sol::this_state lua) {
    setPromptText(*prompts, self, text, original, lua);
  };
  // clang-format off
  state.new_usertype<LuaElement>("Element", sol::no_constructor,
      "valid", &isValid,
      "id", sol::readonly_property(&elementId),
      "get", &child,
      "set_text", &setText,
      "set_prompt", setPromptOf,
      "set_prompt_text", setPromptTextOf,
      "text", &innerText,
      "set_class", &setClass,
      "has_class", &hasClass,
      "attribute", &attribute,
      "set_attribute", &setAttribute,
      "set_property", &setProperty,
      "remove_property", &removeProperty,
      "rect", &rect,
      "pixel_ratio", &pixelRatio,
      "text_width", &textWidth,
      "focus", &focus,
      "has_focus", &hasFocus,
      "click", &click,
      "scroll_to_top", &scrollToTop);
  // clang-format on
}

} // namespace dwe::ui::scripting
