#include "scripting/ScriptedDocument.hpp"

#include <RmlUi/Core/FileInterface.h>

#include <algorithm>
#include <format>

#include "code_trust.hpp"
#include "scripting/ScriptLimits.hpp"
#include "scripting/UiApiBindings.hpp"

namespace dwe::ui {

ScriptedDocument::ScriptedDocument(const Rml::String& tag, Scripting& scripting)
    : Rml::ElementDocument{tag}, scripting_{&scripting},
      environment_{scripting.runner().newEnvironment()}, ownCode_{scripting.trust().loadVerdict()} {
  scripting::bindHooks(environment_, *this);
  if (scripting.trust().sandboxed()) {
    scripting_->api().sandbox(environment_);
  }
}

bool ScriptedDocument::addHook(std::string_view event, sol::reference handler) {
  const bool known = std::ranges::any_of(
      hooks_, [&](const Hook& hook) { return hook.event == event && hook.handler == handler; });
  if (known) {
    return true;
  }
  if (hooks_.size() >= MaxDocumentHooks) {
    return false;
  }
  hooks_.push_back({.event = std::string{event}, .handler = std::move(handler)});
  return true;
}

void ScriptedDocument::removeHook(std::string_view event, const sol::reference& handler) {
  std::erase_if(hooks_,
                [&](const Hook& hook) { return hook.event == event && hook.handler == handler; });
}

std::size_t ScriptedDocument::fireHook(std::string_view event, const UiArguments& table) {
  if (!ownCode_) {
    return 0;
  }
  // A handler may register or remove handlers: the ones registered when the event fired run.
  std::vector<sol::reference> handlers;
  for (const Hook& hook : hooks_) {
    if (hook.event == event) {
      handlers.push_back(hook.handler);
    }
  }
  for (const sol::reference& handler : handlers) {
    const LuaCallee callee{.function = &handler, .environment = &environment_, .name = event};
    scripting_->runner().run(callee, name_, event, table, LuaElement{GetObserverPtr()});
  }
  return handlers.size();
}

void ScriptedDocument::setName(std::string_view name) {
  name_ = name;
  environment_["document_name"] = name_;
  scripting_->api().bindLayout(environment_, name_);
}

void ScriptedDocument::LoadInlineScript(const Rml::String& content, const Rml::String& sourcePath,
                                        int sourceLine) {
  // The script is part of the document, or of a template it reads: both must come from the engine's
  // layers.
  if (auto trusted = scripting_->trust().checkInlineSource(sourcePath); !trusted) {
    ownCode_ = std::move(trusted);
    scripting_->trust().reportRefusedInline();
    return;
  }
  runScript(content, std::format("={}:{}", sourcePath, sourceLine), sourcePath);
}

void ScriptedDocument::LoadExternalScript(const Rml::String& sourcePath) {
  // The script file is the engine's code only if the engine's layers provide it, whoever names it.
  if (auto trusted = scripting_->trust().checkScript(sourcePath); !trusted) {
    scripting_->log().error("ui: {}", trusted.error().message);
    return;
  }
  Rml::String source;
  if (!Rml::GetFileInterface()->LoadFile(sourcePath, source)) {
    scripting_->log().error("ui: could not read the script {}", sourcePath);
    return;
  }
  runScript(source, "@" + sourcePath, sourcePath);
}

void ScriptedDocument::runScript(std::string_view source, const std::string& chunkName,
                                 const Rml::String& sourcePath) {
  auto compiled = scripting_->runner().compile(source, chunkName, environment_);
  if (!compiled) {
    scripting_->log().error("ui: {}", compiled.error().message);
    return;
  }
  scripting_->runner().run(LuaCallee{.function = &*compiled, .environment = nullptr, .name = {}},
                           sourcePath, "load");
}

} // namespace dwe::ui
