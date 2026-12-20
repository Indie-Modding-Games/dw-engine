#pragma once

#include <ScriptVm.hpp>
#include <UiHost.hpp>
#include <UiHostTypes.hpp>
#include <UiValue.hpp>

#include <cstddef>
#include <span>
#include <string_view>

#include "scripting/LuaValues.hpp"
#include "scripting/ScriptHost.hpp"
#include "scripting/ScriptInstancers.hpp"
#include "scripting/ScriptRunner.hpp"
#include "scripting/UiLuaApi.hpp"

namespace dwe::ui {

class CodeTrust;

// The Lua side of the UI: the documents' scripts (ScriptRunner), the UI's Lua API (UiLuaApi) and
// the RmlUi instancers that give documents and event attributes their scripts. Everything runs in
// the UI's own sandboxed ScriptVm.
class Scripting {
public:
  // trust decides which Lua the documents may run, and must outlive this.
  Scripting(script::ScriptVm& vm, ScriptHost host, CodeTrust& trust, const HostLog& log);

  Scripting(const Scripting&) = delete;
  Scripting& operator=(const Scripting&) = delete;
  Scripting(Scripting&&) = delete;
  Scripting& operator=(Scripting&&) = delete;
  ~Scripting() = default;

  // Makes RmlUi create ScriptedDocuments and Lua event listeners. Call after Rml::Initialise.
  void install() { instancers_.install(); }

  // ScriptRunner::call.
  template <typename... Arguments>
  Result<LuaCallResult> call(const LuaCallee& callee, const Arguments&... arguments) {
    return runner_.call(callee, arguments...);
  }

  // Runs the UI API's Lua (UiApiScripts::load).
  void loadApi(const UiHost& host) { api_.loadApi(host); }

  // The event sources the API's Lua declared.
  [[nodiscard]] std::span<const UiEventSource> eventSources() const { return api_.eventSources(); }

  // ScriptRunner::failures.
  [[nodiscard]] std::size_t failures(std::span<const std::string_view> ownerPrefixes) const {
    return runner_.failures(ownerPrefixes);
  }

  [[nodiscard]] CodeTrust& trust() { return *trust_; }
  [[nodiscard]] const HostLog& log() const { return *log_; }
  [[nodiscard]] ScriptRunner& runner() { return runner_; }
  [[nodiscard]] UiLuaApi& api() { return api_; }

private:
  ScriptRunner runner_;
  UiLuaApi api_;
  CodeTrust* trust_;
  const HostLog* log_;
  ScriptInstancers instancers_{*this};
};

} // namespace dwe::ui
