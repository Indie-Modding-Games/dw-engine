#pragma once

#include <RecordingBackend.hpp>

#include <functional>
#include <utility>

namespace dwe::ui_backend {

// The recording backend's entry, with its table changed by Change(table).
template <auto Change>
int changedRecording(std::uint32_t abi, const dwe_ui_host* host, const dwe_ui_backend_api** out,
                     char* error, std::uint32_t cap) {
  if (dwe_ui_backend_entry_recording(abi, host, out, error, cap) != 0) {
    return 1;
  }
  static const dwe_ui_backend_api Changed = [out] {
    dwe_ui_backend_api changed = **out;
    Change(changed);
    return changed;
  }();
  *out = &Changed;
  return 0;
}

// The recording backend with the instance the game made in reach, for tests that own only the Ui.
class RunningRecording {
public:
  // The entry to link, of a backend that uses those capabilities; one backend at a time.
  template <dwe_ui_caps UsesCaps = 0>
  static int entry(std::uint32_t abi, const dwe_ui_host* host, const dwe_ui_backend_api** out,
                   char* error, std::uint32_t cap) {
    constexpr auto Kept = [](dwe_ui_backend_api& api) {
      api.info.uses_caps = UsesCaps;
      api.create = &create;
      api.destroy = &destroy;
    };
    return changedRecording<Kept>(abi, host, out, error, cap);
  }

  // The backend running now; nullptr before its creation and after its end.
  static RecordingBackend* get() { return made != nullptr ? &RecordingBackend::of(made) : nullptr; }

  // The host it runs on, as get().
  static const dwe_ui_host* host() { return running; }

  // What the backend does once with its host at the start of its destroy.
  static void atDestroy(std::function<void(const dwe_ui_host&)> last) {
    lastWords = std::move(last);
  }

private:
  static int create(const dwe_ui_host* host, const dwe_ui_create* config, dwe_ui_backend** out,
                    char* error, std::uint32_t cap) {
    const int created = RecordingBackend::api().create(host, config, out, error, cap);
    made = created != 0 ? *out : nullptr;
    running = created != 0 ? host : nullptr;
    return created;
  }
  static void destroy(dwe_ui_backend* backend) {
    if (const auto last = std::exchange(lastWords, nullptr)) {
      last(*running);
    }
    made = nullptr;
    running = nullptr;
    RecordingBackend::api().destroy(backend);
  }

  static inline dwe_ui_backend* made = nullptr;
  static inline const dwe_ui_host* running = nullptr;
  static inline std::function<void(const dwe_ui_host&)> lastWords;
};

} // namespace dwe::ui_backend
