#include <NativeUiContract.hpp>

#include <array>

namespace dwe::ui {
namespace {

// The engine's own Lua API, the same for every document (scripting/): the ui table, hooks,
// the text function, the document's elements and events, and the handlers a document may define.
constexpr UiContractEntry native(std::string_view space, std::string_view name, UiValueKind value,
                                 std::string_view signature, std::string_view summary) {
  return {.screen = space,
          .kind = UiContractKind::Function,
          .name = name,
          .value = value,
          .summary = summary,
          .signature = signature};
}

constexpr UiValueKind NoValue = UiValueKind::None;
constexpr UiValueKind BooleanValue = UiValueKind::Boolean;
constexpr UiValueKind NumberValue = UiValueKind::Number;
constexpr UiValueKind TextValue = UiValueKind::Text;
constexpr UiValueKind AnyValue = UiValueKind::Any;
constexpr UiValueKind TableValue = UiValueKind::Table;

constexpr std::array NativeContract{
    native("ui", "ui.setting", AnyValue, "(name: string): any",
           "The value of a setting the game publishes; nil if it does not publish it."),
    native("ui", "ui.send", NoValue, "(name: string, value: any?)",
           "Sends a command to the game, which handles it once."),
    native("ui", "ui.report", NoValue, "(name: string, value: any?)",
           "Tells the game a state; the game reads the last value when it needs it."),
    native("ui", "ui.show", NoValue, "(screen: string, modal: boolean?, args: table?)",
           "Shows a screen; modal takes the navigation. args reaches its on_show."),
    native("ui", "ui.hide", NoValue, "(screen: string)", "Hides a screen."),
    native("ui", "ui.is_visible", BooleanValue, "(screen: string): boolean",
           "Whether a screen is visible."),
    native("ui", "ui.layout", TextValue, "(option: string): string?",
           "The value the skin gives a layout option on this screen; nil without one."),
    native("ui", "ui.prompt", TextValue, "(action: string): string",
           "The name of the control that performs an action on the device in use."),
    native("ui", "ui.device", TextValue, "(): string",
           "The device in use: keyboard_mouse or gamepad."),
    native("ui", "ui.gamepad_family", TextValue, "(): string", "The family of the gamepad in use."),
    native("ui", "ui.frames", NumberValue, "(): number",
           "The frames drawn so far: after a slow one, on_tick runs many times before the next."),
    native("ui", "ui.languages", TableValue, "(): string[]",
           "The languages the player can choose."),
    native(
        "ui", "ui.upper", TextValue, "(text: string, language?: string): string",
        "The text in capitals, accented, Vietnamese, Greek and Cyrillic letters too (`string.upper` only "
        "knows ASCII), as the language writes them (Turkish İ, Greek without accents): the one given, "
        "else the player's."),
    native("ui", "ui.lower", TextValue, "(text: string, language?: string): string",
           "The text in small letters, in the same alphabets and languages."),
    native("ui", "ui.skins", TableValue, "(): string[]", "The skins the player can choose."),
    native("ui", "ui.skin_name_key", TextValue, "(id: string): string",
           "The text key of a skin's name; empty if it does not exist."),
    native("ui", "ui.cue", BooleanValue, "(name: string): boolean",
           "Plays box_open, box_close or confirm; false for any other name."),
    native("ui", "t", TextValue, "(key: string, args: table?): string",
           "The text of a key in the player's language, with its placeholders filled in."),
    native("ui", "document_name", TextValue, "",
           "The name the interface loaded the document with."),
    native("hooks", "hooks.on", NoValue,
           "(event: string, handler: fun(event: table, document: Element))",
           "Calls handler each time the event arrives; up to 64 per document."),
    native("hooks", "hooks.off", NoValue, "(event: string, handler: function)",
           "Stops calling handler for that event."),
    native("document", "on_show", NoValue, "(document: Element, args: table)",
           "Called by the interface when the document is shown."),
    native("document", "on_hide", NoValue, "(document: Element)",
           "Called by the interface when the document is hidden."),
    native("document", "on_setting", NoValue, "(document: Element, name: string)",
           "Called by the interface when a setting changes, with the document visible."),
    native("document", "on_action", BooleanValue, "(document: Element, action: string): boolean?",
           "A navigation action (confirm, cancel, menu...); true if the document handles it."),
    native("document", "on_tick", NoValue, "(document: Element, seconds: number)",
           "Every frame while the document is visible."),
    native("document", "on_device", NoValue, "(document: Element)",
           "The device in use or the player's controls changed."),
    native("document", "on_language", NoValue, "(document: Element)", "The language changed."),
    native("Element", "Element:valid", BooleanValue, "(): boolean", "Whether the element exists."),
    native("Element", "Element.id", TextValue, "", "Its id (a read-only field)."),
    native("Element", "Element:get", TableValue, "(id: string): Element",
           "The element with that id inside this one."),
    native("Element", "Element:set_text", NoValue, "(text: string)", "Sets its text."),
    native("Element", "Element:set_prompt", NoValue, "(action: string, icon: boolean?)",
           "Turns it into the picture of the control that performs the action; `key:<name>` "
           "(`key:enter`, `key:backspace`) is that key itself, on the keyboard only."),
    native("Element", "Element:set_prompt_text", NoValue, "(text: string, original: boolean?)",
           "Sets a text with its {prompt:action} marks drawn as controls."),
    native("Element", "Element:text", TextValue, "(): string", "Its content."),
    native("Element", "Element:set_class", NoValue, "(name: string, on: boolean)",
           "Adds or removes a class."),
    native("Element", "Element:has_class", BooleanValue, "(name: string): boolean",
           "Whether it has a class."),
    native("Element", "Element:attribute", TextValue, "(name: string): string?",
           "The value of an attribute; nil without one."),
    native("Element", "Element:set_attribute", NoValue, "(name: string, value: string)",
           "Sets an attribute; not an event one (on...)."),
    native("Element", "Element:set_property", NoValue, "(name: string, value: string)",
           "Sets a style property."),
    native("Element", "Element:remove_property", NoValue, "(name: string)",
           "Removes a property that set_property set."),
    native("Element", "Element:rect", NumberValue, "(): number, number, number, number",
           "Its box in dp from the window's corner: left, top, width and height."),
    native("Element", "Element:pixel_ratio", NumberValue, "(): number",
           "The window's pixels in one dp, to put a box on whole pixels."),
    native("Element", "Element:text_width", NumberValue, "(text: string): number",
           "How wide a text would be in its font, in letters' sizes (em)."),
    native("Element", "Element:focus", NoValue, "()", "Gives it the focus."),
    native("Element", "Element:has_focus", BooleanValue, "(): boolean",
           "Whether it has the focus."),
    native("Element", "Element:click", NoValue, "()", "Presses it."),
    native("Element", "Element:scroll_to_top", NoValue, "()", "Scrolls a list back to the top."),
    native("Event", "Event.type", TextValue, "", "The event's type (a read-only field)."),
    native("Event", "Event.wheel", NumberValue, "",
           "How far the wheel turned, positive downward (a read-only field)."),
    native("Event", "Event:stop", NoValue, "()", "Stops the event from bubbling up."),
};

} // namespace

std::span<const UiContractEntry> nativeUiContract() {
  return NativeContract;
}

} // namespace dwe::ui
