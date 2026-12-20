#pragma once

#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/ObserverPtr.h>
#include <sol/sol.hpp>

#include <memory>
#include <string_view>

namespace dwe::ui {

// An element seen from Lua. It does not keep the element alive: once the element is gone every
// method does nothing and returns nil.
struct LuaElement {
  Rml::ObserverPtr<Rml::Element> element;
};

// An event seen from Lua, valid only while its handler runs.
struct LuaEvent {
  std::shared_ptr<Rml::Event*> event;
};

// A function to call: compiled code, or a function a document's environment defines (none when it
// does not).
struct LuaCallee {
  const sol::reference* function = nullptr;
  const sol::environment* environment = nullptr;
  std::string_view name;
};

// What a call into Lua did.
struct LuaCallResult {
  // False when the environment does not define the function.
  bool called = false;
  // Whether its first result was true.
  bool returnedTrue = false;
};

} // namespace dwe::ui
