#include <PlatformEvents.hpp>
#include <RecordingBackend.hpp>
#include <RmlUiBackend.hpp>
#include <StandInBasePacks.hpp>
#include <Ui.hpp>

#include <doctest/doctest.h>
#include <dwe_ui_documents.h>

#include <cstdint>
#include <memory>
#include <vector>

#include "OpenTestUi.hpp"

namespace dwe::contract {
namespace {

struct Size {
  int width = 0;
  int height = 0;
  bool operator==(const Size&) const = default;
};

constexpr Size Wide{.width = 1920, .height = 1080};

using Sizes = std::vector<Size>;

// A backend whose calls that carry the window's size only keep it.
template <dwe_ui_backend_entry_fn Entry>
class KeepingSizes {
public:
  static inline Sizes looks;
  static inline Sizes documentEvents;
  static inline Sizes documentLooks;

  static int entry(std::uint32_t abi, const dwe_ui_host* host, const dwe_ui_backend_api** out,
                   char* error, std::uint32_t cap) {
    if (Entry(abi, host, &original, error, cap) != 0) {
      return 1;
    }
    look = *original->look;
    look.set_look = &setLook;
    table = *original;
    table.look = &look;
    table.extension = &extension;
    *out = &table;
    return 0;
  }

  static void resize(ui::Ui& ui) {
    looks.clear();
    documentEvents.clear();
    documentLooks.clear();
    ui.handleEvent(platform::WindowResized{.width = Wide.width, .height = Wide.height});
  }

private:
  static void setLook(dwe_ui_backend* /*backend*/, const dwe_ui_look* made) {
    looks.push_back({.width = made->width, .height = made->height});
  }
  static int documentEvent(dwe_ui_backend* /*backend*/, const dwe_ui_doc_event* event) {
    if (event->type == DWE_UI_DOC_EV_RESIZE) {
      documentEvents.push_back({.width = event->width, .height = event->height});
    }
    return 0;
  }
  static void documentLook(dwe_ui_backend* /*backend*/, std::int32_t width, std::int32_t height) {
    documentLooks.push_back({.width = width, .height = height});
  }

  static const void* extension(const char* name, std::uint32_t length) {
    const void* found =
        original->extension != nullptr ? original->extension(name, length) : nullptr;
    if (found == nullptr) {
      return nullptr;
    }
    documents = *static_cast<const dwe_ui_documents_api*>(found);
    docFrame = *documents.frame;
    docFrame.event = &documentEvent;
    documents.frame = &docFrame;
    docLook = *documents.look;
    docLook.resize = &documentLook;
    documents.look = &docLook;
    return &documents;
  }

  static inline const dwe_ui_backend_api* original = nullptr;
  static inline dwe_ui_backend_api table{};
  static inline dwe_ui_look_api look{};
  static inline dwe_ui_documents_api documents{};
  static inline dwe_ui_doc_frame_api docFrame{};
  static inline dwe_ui_doc_look_api docLook{};
};

} // namespace

TEST_CASE("a backend without documents hears of the window's new size once, in its look") {
  using Backend = KeepingSizes<&dwe_ui_backend_entry_recording>;
  const test_support::StandInBasePacks packs{DWE_GAME_PACK};
  const std::unique_ptr<ui::Ui> ui = openUi(packs, &Backend::entry);
  Backend::resize(*ui);
  CHECK(Backend::looks == Sizes{Wide});
  CHECK(ui->dpRatio() == doctest::Approx(1.5F));
}

TEST_CASE("a backend with documents hears of the window's new size once, as an event") {
  using Backend = KeepingSizes<&dwe_ui_backend_entry_rmlui>;
  const test_support::StandInBasePacks packs{DWE_GAME_PACK};
  const std::unique_ptr<ui::Ui> ui = openUi(packs, &Backend::entry);
  Backend::resize(*ui);
  CHECK(Backend::documentEvents == Sizes{Wide});
  CHECK(Backend::documentLooks.empty());
  CHECK(Backend::looks.empty());
}

} // namespace dwe::contract
