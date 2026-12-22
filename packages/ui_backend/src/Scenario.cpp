#include <RecordingBackend.hpp>

#include <tuple>

namespace dwe::ui_backend {

namespace {

std::vector<dwe_ui_field> lent(const Step& step) {
  std::vector<dwe_ui_field> fields;
  fields.reserve(step.fields.size());
  for (const StepField& field : step.fields) {
    fields.push_back({.key = field.key, .value = field.value.get()});
  }
  return fields;
}

} // namespace

void replay(const dwe_ui_backend_api& api, dwe_ui_backend* backend, std::span<const Step> scenario,
            const Publish& publish) {
  const dwe_ui_frame_api& frame = *api.frame;
  const dwe_ui_screen_api& screens = *api.screens;
  for (const Step& step : scenario) {
    const std::vector<dwe_ui_field> fields = lent(step);
    const auto count = static_cast<std::uint32_t>(fields.size());
    switch (step.kind) {
    case StepKind::Setting:
      publish(step.key, step.value);
      frame.settings_changed(backend, &step.key, 1);
      break;
    case StepKind::Tick:
      frame.tick(backend, nullptr, 0, DWE_UI_DEVICE_KEYBOARD_MOUSE, 0.0);
      break;
    case StepKind::Event:
      std::ignore = frame.fire_event(backend, step.key, fields.data(), count);
      break;
    case StepKind::Update:
      frame.update(backend, 0.0);
      break;
    case StepKind::ScreenOpen:
      std::ignore = screens.open(backend, step.number, step.value.get().v.u != 0 ? 1 : 0,
                                 fields.data(), count);
      break;
    case StepKind::ScreenClose:
      screens.close(backend, step.number);
      break;
    default:
      break;
    }
  }
}

} // namespace dwe::ui_backend
