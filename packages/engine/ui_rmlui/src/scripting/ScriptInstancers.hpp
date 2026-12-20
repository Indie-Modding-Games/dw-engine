#pragma once

#include <RmlUi/Core/ElementInstancer.h>
#include <RmlUi/Core/EventListenerInstancer.h>

namespace dwe::ui {

class Scripting;

// Makes RmlUi's documents ScriptedDocuments.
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

// The instancers that give RmlUi's documents and event attributes their scripts.
class ScriptInstancers {
public:
  explicit ScriptInstancers(Scripting& scripting) : documents_{scripting}, listeners_{scripting} {}

  // Makes RmlUi create ScriptedDocuments and Lua event listeners. Call after Rml::Initialise.
  void install();

private:
  DocumentInstancer documents_;
  ListenerInstancer listeners_;
};

} // namespace dwe::ui
