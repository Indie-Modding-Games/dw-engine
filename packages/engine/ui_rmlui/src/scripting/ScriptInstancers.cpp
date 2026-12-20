#include "scripting/ScriptInstancers.hpp"

#include <UiHostTypes.hpp>

#include <RmlUi/Core/EventListener.h>
#include <RmlUi/Core/Factory.h>

#include <format>
#include <memory>
#include <optional>
#include <utility>

#include "BackendMessages.hpp"
#include "code_trust.hpp"
#include "scripting/ScriptedDocument.hpp"

namespace dwe::ui {
namespace {

ScriptedDocument* scriptedOwner(Rml::Element* element) {
  return dynamic_cast<ScriptedDocument*>(element != nullptr ? element->GetOwnerDocument()
                                                            : nullptr);
}

// The handler of an event attribute: its Lua code runs with `event`, `element` and `document` as
// locals, in the environment of the element's document. It is compiled the first time it runs,
// because the element is not in its document yet when RmlUi creates the listener.
class LuaListener final : public Rml::EventListener {
public:
  explicit LuaListener(Rml::String code) : code_{std::move(code)} {}

  void ProcessEvent(Rml::Event& event) override {
    Rml::Element* element = event.GetCurrentElement();
    ScriptedDocument* document = scriptedOwner(element);
    // A document whose load turned out to read a template from a mod runs none of its own code.
    if (document == nullptr || !document->ownCode() || !compile(*document, event)) {
      return;
    }
    auto handle = std::make_shared<Rml::Event*>(&event);
    document->scripting().runner().run(
        LuaCallee{.function = &*compiled_, .environment = nullptr, .name = {}}, document->name(),
        event.GetType(), LuaEvent{handle}, LuaElement{element->GetObserverPtr()},
        LuaElement{document->GetObserverPtr()});
    // A script that kept the event cannot use it after the handler.
    *handle = nullptr;
  }

  // RmlUi hands listeners made by an instancer to the element, which detaches them when it no
  // longer needs them.
  void OnDetach(Rml::Element* /*element*/) override {
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory): RmlUi's ownership of instanced listeners.
    delete this;
  }

private:
  // Compiles the code the first time; whether there is code to run.
  bool compile(ScriptedDocument& document, const Rml::Event& event) {
    if (!compiled_) {
      auto compiled = document.scripting().runner().compile(
          "local event, element, document = ...\n" + code_,
          std::format("={}:{}", document.GetSourceURL(), event.GetType()), document.environment());
      if (!compiled) {
        document.scripting().log().error("ui: {}", compiled.error().message);
        code_.clear();
        compiled_ = sol::protected_function{};
        return false;
      }
      compiled_ = std::move(*compiled);
    }
    return compiled_->valid();
  }

  Rml::String code_;
  std::optional<sol::protected_function> compiled_;
};

} // namespace

Rml::ElementPtr DocumentInstancer::InstanceElement(Rml::Element* /*parent*/, const Rml::String& tag,
                                                   const Rml::XMLAttributes& /*attributes*/) {
  // NOLINTNEXTLINE(cppcoreguidelines-owning-memory): RmlUi gives the element back to ReleaseElement.
  return Rml::ElementPtr{new ScriptedDocument{tag, *scripting_}};
}

void DocumentInstancer::ReleaseElement(Rml::Element* element) {
  // NOLINTNEXTLINE(cppcoreguidelines-owning-memory): the other half of InstanceElement.
  delete element;
}

Rml::EventListener* ListenerInstancer::InstanceEventListener(const Rml::String& value,
                                                             Rml::Element* element) {
  // While a document loads, its elements are not in it yet: the load's verdict applies. Later, the
  // element's document's. An element with neither is refused.
  CodeTrust& trust = scripting_->trust();
  Result<void> trusted = fail(std::string{messages::CodeOutsideLoad});
  if (trust.loading()) {
    trusted = trust.loadVerdict();
  } else if (ScriptedDocument* document = scriptedOwner(element); document != nullptr) {
    trusted = document->ownCode();
  }
  if (!trusted) {
    if (trust.loading()) {
      trust.reportRefusedInline();
    } else {
      scripting_->log().error("ui: {}", trusted.error().message);
    }
    return nullptr;
  }
  // NOLINTNEXTLINE(cppcoreguidelines-owning-memory): deleted by OnDetach.
  return new LuaListener{value};
}

void ScriptInstancers::install() {
  Rml::Factory::RegisterElementInstancer("body", &documents_);
  Rml::Factory::RegisterEventListenerInstancer(&listeners_);
}

} // namespace dwe::ui
