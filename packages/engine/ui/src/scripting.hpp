#pragma once

#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>
#include <dwe/core/log.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/script/script_vm.hpp>
#include <dwe/ui/prompts.hpp>
#include <dwe/ui/ui.hpp>

#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/ElementInstancer.h>
#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/EventListenerInstancer.h>
#include <RmlUi/Core/ObserverPtr.h>
#include <sol/sol.hpp>

#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace dwe::ui {

class Scripting;
class CodeTrust;

// The longest name (element id, class, document, command, setting) and text a script may pass to
// the UI, in bytes.
inline constexpr std::size_t MaxScriptName = 256;
inline constexpr std::size_t MaxScriptText = std::size_t{64} * 1024;
// The most placeholder values one call of t() may pass.
inline constexpr std::size_t MaxTextArguments = 16;
// The most arguments one ui.show passes to the document it shows.
inline constexpr std::size_t MaxShowArguments = 16;
// The global function that gives the text of a key: t(key[, {name = value}]).
inline constexpr std::string_view TextFunction = "t";
// The table of the UI's functions (ui.send, ui.setting...).
inline constexpr std::string_view UiTable = "ui";
// The table of a document's event handlers: hooks.on(event, handler), hooks.off(event, handler).
inline constexpr std::string_view HooksTable = "hooks";
// The most handlers one document may register with hooks.on.
inline constexpr std::size_t MaxDocumentHooks = 64;
// The folder of the UI API's Lua (ui/api/<namespace>.lua): run once with the UI's globals before
// any document, so every document's environment holds a copy of its tables.
inline constexpr std::string_view ApiFolder = "ui/api/";

// What the Lua API asks of the UI.
struct ScriptHost {
  // Queues a command for the app; false when the queue is full.
  std::function<bool(UiCommand)> send;
  // Whether an addon's document may send a command (Ui::setAddonCommandFilter).
  std::function<bool(std::string_view)> addonCommand;
  // Keeps the latest value a document reports for the game to read when it draws; false when the
  // documents report too many names.
  std::function<bool(UiCommand)> report;
  std::function<UiValue(std::string_view)> setting;
  std::function<std::string(std::string_view)> prompt;
  // The glyph of the control that triggers an action on the device in use (prompts.hpp).
  std::function<PromptGlyph(std::string_view)> glyph;
  // The text of a key in the player's language with its placeholders filled.
  std::function<std::string(std::string_view, std::span<const localization::TextArgument>)> text;
  // The languages the player can choose.
  std::function<std::vector<std::string>()> languages;
  // The skins the player can choose, by id, and the text key of a skin's name (empty for an unknown
  // id).
  std::function<std::vector<std::string>()> skins;
  std::function<std::string(std::string_view)> skinNameKey;
  // A layout option the skin sets on a screen (ui.layout), nullopt when it sets none.
  std::function<std::optional<std::string>(std::string_view, std::string_view)> layout;
  std::function<std::string()> device;
  std::function<std::string()> gamepadFamily;
  // Shows a document; a modal one takes the navigation, as the menu document does when the game
  // opens it.
  std::function<void(std::string_view, bool, const UiArguments&)> show;
  // A sound a script plays (ui.cue): a box's "box_open" or "box_close", or "confirm" for a press
  // the navigation does not see; false for any other name.
  std::function<bool(std::string_view)> cue;
  std::function<void(std::string_view)> hide;
  std::function<bool(std::string_view)> isVisible;
};

// An element seen from Lua. It does not keep the element alive: once the element is gone every
// method does nothing and returns nil.
struct LuaElement {
  Rml::ObserverPtr<Rml::Element> element;
};

// An event seen from Lua, valid only while its handler runs.
struct LuaEvent {
  std::shared_ptr<Rml::Event*> event;
};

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

  Scripting* scripting_;
  sol::environment environment_;
  std::string name_;
  core::Result<void> ownCode_;
  std::vector<Hook> hooks_;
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

// The Lua side of the UI: the `ui` table, the Element and Event types, and the RmlUi instancers
// that give documents and event attributes their scripts. Everything runs in the UI's own sandboxed
// ScriptVm.
//
// Lua raises errors with longjmp, which skips C++ destructors. Calls into Lua therefore convert
// their arguments and run inside one lua_pcall (call()), and the API's functions keep no C++ object
// alive while Lua may raise: they take strings as views into Lua's own, and push their results in a
// protected call after which only plain values remain.
class Scripting {
public:
  // trust decides which Lua the documents may run, and must outlive this.
  Scripting(script::ScriptVm& vm, ScriptHost host, CodeTrust& trust);

  Scripting(const Scripting&) = delete;
  Scripting& operator=(const Scripting&) = delete;
  Scripting(Scripting&&) = delete;
  Scripting& operator=(Scripting&&) = delete;
  ~Scripting() = default;

  // Makes RmlUi create ScriptedDocuments and Lua event listeners. Call after Rml::Initialise.
  void install();

  // Compiles Lua source as text in an environment.
  core::Result<sol::protected_function> compile(std::string_view source, std::string_view chunkName,
                                                const sol::environment& environment);

  // Calls a function with the arguments (elements, events, strings, numbers). Only the outermost
  // call gets a fresh instruction budget: a handler that clicks an element or shows a document runs
  // other handlers inside its own call, and those must not refill its budget.
  template <typename... Arguments>
  core::Result<LuaCallResult> call(const LuaCallee& callee, const Arguments&... arguments);

  // call(), logging an error as `ui script <owner> <what>: ...`. Returns whether the function
  // returned true.
  template <typename... Arguments>
  bool run(const LuaCallee& callee, std::string_view owner, std::string_view what,
           const Arguments&... arguments);

  // A fresh environment for a document: copies of the global libraries and of `ui`, and no way back
  // to the globals.
  sol::environment newEnvironment();

  // Gives a document's copy of `ui` its layout(option) function, which reads the options the skin
  // sets on that screen.
  void bindLayout(sol::environment& environment, const std::string& screen);

  // Gives a document's environment its own `hooks` table, whose handlers go to that document.
  void bindHooks(sol::environment& environment, ScriptedDocument& document);
  // An addon's document (CodeTrust::sandboxed): its ui.send takes only the commands the game
  // allows addons (ScriptHost::addonCommand) and raises on any other. Its copies of the UI API's
  // namespaces call the API's functions as an addon: whatever those send goes through the same
  // filter, though they send with the global ui.send.
  void sandbox(sol::environment& environment);

  // Runs the UI API's Lua (ApiFolder) with the globals, in the order of the files' names. A file
  // from outside the engine's layers does not run; an error is logged and the next file runs.
  // While they run, and only then, the global event_source(setting, event[, value]) declares that
  // a change of the setting (to that value, when one is given) fires the event (UiEventSource): the
  // API's events over the settings the game publishes.
  void loadApi(const assets::VirtualFileSystem& files);

  // The event sources the API's Lua declared.
  [[nodiscard]] std::span<const UiEventSource> eventSources() const { return eventSources_; }

  [[nodiscard]] CodeTrust& trust() { return *trust_; }

  // How many calls run() logged as failed for owners (a document's name, or a script's path) that
  // start with one of the prefixes: an addon's documents, "<id>.", and files, "<its folder>/".
  [[nodiscard]] std::size_t failures(std::span<const std::string_view> ownerPrefixes) const;

private:
  class DocumentInstancer final : public Rml::ElementInstancer {
  public:
    explicit DocumentInstancer(Scripting& scripting) : scripting_{&scripting} {}
    Rml::ElementPtr InstanceElement(Rml::Element* parent, const Rml::String& tag,
                                    const Rml::XMLAttributes& attributes) override;
    void ReleaseElement(Rml::Element* element) override;

  private:
    Scripting* scripting_;
  };

  // Makes the listener of an event attribute such as onclick, which is Lua written inside a
  // document: none when the document may not run its own code.
  class ListenerInstancer final : public Rml::EventListenerInstancer {
  public:
    explicit ListenerInstancer(Scripting& scripting) : scripting_{&scripting} {}
    Rml::EventListener* InstanceEventListener(const Rml::String& value,
                                              Rml::Element* element) override;

  private:
    Scripting* scripting_;
  };

  // The argument pack of one call, read by the trampoline inside the protected call.
  template <typename... Arguments>
  struct CallFrame {
    const LuaCallee* callee;
    std::tuple<const Arguments&...> arguments;
  };

  template <typename... Arguments>
  static int trampoline(lua_State* state);

  // Pushes the callee: true when there is a function to call.
  static bool pushCallee(lua_State* state, const LuaCallee& callee);

  static void pushArgument(lua_State* state, const LuaElement& element);
  static void pushArgument(lua_State* state, const LuaEvent& event);
  static void pushArgument(lua_State* state, std::string_view text);
  static void pushArgument(lua_State* state, double number);
  static void pushArgument(lua_State* state, std::span<const std::string> texts);
  static void pushArgument(lua_State* state, const UiArguments& arguments);

  // Runs a pushed function and its arguments protected; afterwards the stack is back to `top`.
  static core::Result<LuaCallResult> protectedCall(lua_State* state, int top);

  void registerApi();

  // The names of the global tables now.
  std::vector<std::string> globalTables();

  // A sandboxed copy of an API function (upvalue 1 the function, 2 this): runs it as an addon.
  static int callApiAsAddon(lua_State* state);

  script::ScriptVm* vm_;
  ScriptHost host_;
  std::vector<UiEventSource> eventSources_;
  // The global tables the UI API's Lua made: its namespaces.
  std::vector<std::string> apiNamespaces_;
  // How many API functions an addon called are running: the global ui.send then filters as an
  // addon's.
  int addonApiCalls_ = 0;
  std::map<std::string, std::size_t, std::less<>> failures_;
  CodeTrust* trust_;
  DocumentInstancer documentInstancer_{*this};
  ListenerInstancer listenerInstancer_{*this};
};

template <typename... Arguments>
int Scripting::trampoline(lua_State* state) {
  // Only plain pointers are alive here: an error raised while pushing unwinds to protectedCall's
  // lua_pcall.
  const auto* frame = static_cast<const CallFrame<Arguments...>*>(lua_touserdata(state, 1));
  if (!pushCallee(state, *frame->callee)) {
    lua_pushboolean(state, 0);
    lua_pushboolean(state, 0);
    return 2;
  }
  const int function = lua_gettop(state);
  std::apply([state](const auto&... argument) { (pushArgument(state, argument), ...); },
             frame->arguments);
  lua_call(state, lua_gettop(state) - function, 1);
  lua_pushboolean(state, 1);
  lua_insert(state, -2);
  return 2;
}

template <typename... Arguments>
core::Result<LuaCallResult> Scripting::call(const LuaCallee& callee,
                                            const Arguments&... arguments) {
  // Nested calls (a document's script calling into another) share the budget of the outermost one.
  const script::ScriptCall scope{*vm_};
  lua_State* state = scope.lua().lua_state();
  const int top = lua_gettop(state);
  CallFrame<Arguments...> frame{.callee = &callee, .arguments = {arguments...}};
  if (lua_checkstack(state, 2) == 0) {
    return core::fail("the script has no memory left");
  }
  lua_pushcfunction(state, &Scripting::trampoline<Arguments...>);
  lua_pushlightuserdata(state, &frame);
  return protectedCall(state, top);
}

template <typename... Arguments>
bool Scripting::run(const LuaCallee& callee, std::string_view owner, std::string_view what,
                    const Arguments&... arguments) {
  auto result = call(callee, arguments...);
  if (!result) {
    core::logError("ui script {} {}: {}", owner, what, result.error().message);
    ++failures_[std::string{owner}];
    return false;
  }
  return result->returnedTrue;
}

template <typename... Arguments>
bool ScriptedDocument::callHandler(std::string_view function, const Arguments&... arguments) {
  const LuaCallee callee{.function = nullptr, .environment = &environment_, .name = function};
  return scripting_->run(callee, name_, function, LuaElement{GetObserverPtr()}, arguments...);
}

} // namespace dwe::ui
