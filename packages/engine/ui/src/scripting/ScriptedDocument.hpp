#pragma once

#include <CoreError.hpp>
#include <UiValue.hpp>

#include <RmlUi/Core/ElementDocument.h>
#include <sol/sol.hpp>

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "scripting/LuaValues.hpp"
#include "scripting/Scripting.hpp"

namespace dwe::ui {

// A document whose scripts, and the handlers in its event attributes (onclick="..."), run in its
// own Lua environment, so two documents may define functions with the same names. The environment
// holds its own copies of the libraries and of the `ui` table, so a document cannot change what
// another one sees.
class ScriptedDocument final : public Rml::ElementDocument {
public:
  ScriptedDocument(const Rml::String& tag, Scripting& scripting);

  void LoadInlineScript(const Rml::String& content, const Rml::String& sourcePath,
                        int sourceLine) override;
  void LoadExternalScript(const Rml::String& sourcePath) override;

  // The name the UI knows the document by, also visible to its scripts as `document_name`.
  void setName(std::string_view name);

  // Whether the document may run the Lua written inside it (CodeTrust). Until its load ends it may
  // not.
  void setOwnCode(core::Result<void> verdict) { ownCode_ = std::move(verdict); }
  [[nodiscard]] const core::Result<void>& ownCode() const { return ownCode_; }
  [[nodiscard]] const std::string& name() const { return name_; }

  [[nodiscard]] sol::environment& environment() { return environment_; }
  [[nodiscard]] Scripting& scripting() { return *scripting_; }

  // Calls a function of the document's environment, if it defines one, with the document and the
  // arguments. Returns whether the function returned true; errors are logged.
  template <typename... Arguments>
  bool callHandler(std::string_view function, const Arguments&... arguments);

  // The document's handlers of the UI API's events (hooks.on). A function registered twice for one
  // event runs once; past MaxDocumentHooks a registration fails.
  [[nodiscard]] bool addHook(std::string_view event, sol::reference handler);
  void removeHook(std::string_view event, const sol::reference& handler);
  // Calls every handler of the event with a table of its own and the document, in the order they
  // were registered. Returns how many ran; errors are logged with the document's name.
  std::size_t fireHook(std::string_view event, const UiArguments& table);

private:
  struct Hook {
    std::string event;
    sol::reference handler;
  };

  // Runs a script the document brought, compiled, logging its errors under the script's path.
  void runScript(std::string_view source, const std::string& chunkName,
                 const Rml::String& sourcePath);

  Scripting* scripting_;
  sol::environment environment_;
  std::string name_;
  core::Result<void> ownCode_;
  std::vector<Hook> hooks_;
};

template <typename... Arguments>
bool ScriptedDocument::callHandler(std::string_view function, const Arguments&... arguments) {
  const LuaCallee callee{.function = nullptr, .environment = &environment_, .name = function};
  return scripting_->runner().run(callee, name_, function, LuaElement{GetObserverPtr()},
                                  arguments...);
}

} // namespace dwe::ui
