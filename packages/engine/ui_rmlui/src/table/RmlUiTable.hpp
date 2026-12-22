#pragma once

#include <RmlUiBackend.hpp>
#include <UiAddon.hpp>
#include <UiContractKeys.hpp>
#include <UiContractValue.hpp>

#include <dwe_ui_documents.h>

#include <memory>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "document/CommandQueue.hpp"

// The RmlUi backend behind the C table of dwe_ui_backend.h: what create makes, and the opaque
// dwe_ui_backend every call gets back.
namespace dwe::ui::rmlui_table {

// One backend made through the table: the RmlUi backend, the host it runs behind, the contract's
// keys over the host's table, and what the documents send, passed to the host's contract table.
class Instance final : public MessageSink {
public:
  Instance(std::unique_ptr<RmlUiBackend> made, const dwe_ui_host& host);
  ~Instance() override;
  Instance(const Instance&) = delete;
  Instance& operator=(const Instance&) = delete;
  Instance(Instance&&) = delete;
  Instance& operator=(Instance&&) = delete;

  [[nodiscard]] RmlUiBackend& backend() const { return *backend_; }
  [[nodiscard]] const dwe_ui_host& host() const { return *host_; }
  [[nodiscard]] const ContractKeys& keys() const { return keys_; }
  // The look the core table's set_look last pushed.
  [[nodiscard]] dwe_ui_look& look() { return look_; }
  // The overflowing texts the last inspect call found, which its slices point into.
  [[nodiscard]] std::vector<UiInspection::TextOverflow>& overflows() const { return overflows_; }

  SendResult command(const UiCommand& command, bool fromAddon) override;
  bool report(const UiCommand& report) override;
  void cue(UiCue cue) override;

private:
  // A key for a name the documents use; none (and one warning per name) when the contract lacks it.
  [[nodiscard]] std::optional<dwe_ui_key> keyFor(std::uint8_t kind, std::string_view name);

  std::unique_ptr<RmlUiBackend> backend_;
  const dwe_ui_host* host_;
  ContractKeys keys_;
  dwe_ui_look look_{};
  mutable std::vector<UiInspection::TextOverflow> overflows_;
  std::set<std::string, std::less<>> unknown_;
};

[[nodiscard]] inline Instance& self(dwe_ui_backend* backend) {
  return *reinterpret_cast<Instance*>(backend);
}

[[nodiscard]] inline const Instance& self(const dwe_ui_backend* backend) {
  return *reinterpret_cast<const Instance*>(backend);
}

[[nodiscard]] inline std::string_view viewOf(dwe_ui_slice slice) {
  return slice.data == nullptr ? std::string_view{} : std::string_view{slice.data, slice.length};
}

[[nodiscard]] inline std::string_view viewOf(const char* text, std::uint32_t length) {
  return text == nullptr ? std::string_view{} : std::string_view{text, length};
}

[[nodiscard]] inline std::string_view viewOf(const char* text) {
  return text == nullptr ? std::string_view{} : std::string_view{text};
}

[[nodiscard]] inline dwe_ui_slice sliceOf(std::string_view text) {
  return {.data = text.data(), .length = static_cast<std::uint32_t>(text.size())};
}

// A pointer, wheel or focus event for the documents: true when they took it. The wheel's steps are
// `dx` and `dy`.
[[nodiscard]] bool pointerEvent(FrameCalls& frame, std::uint32_t type, float x, float y,
                                std::uint32_t button, float dx, float dy);
// Writes a text into a caller's buffer: the bytes it takes, the buffer holds it when it fits.
std::uint32_t written(std::string_view text, char* out, std::uint32_t cap);
// The same for a list, one per line.
std::uint32_t writtenLines(std::span<const std::string> lines, char* out, std::uint32_t cap);
// Named values as the documents' arguments table.
[[nodiscard]] UiArguments argumentsOf(const dwe_ui_named_value* values, std::uint32_t count);
// An addon.yaml as the host passed it.
[[nodiscard]] Result<UiAddon> addonOf(const dwe_ui_addon_desc& desc);

// The groups of the core table and of the documents extension.
[[nodiscard]] const dwe_ui_documents_api& documents();
[[nodiscard]] const dwe_ui_doc_addons_api& documentAddons();
[[nodiscard]] const dwe_ui_doc_inspect_api& documentInspect();
[[nodiscard]] const dwe_ui_addon_api& coreAddons();
[[nodiscard]] const dwe_ui_dev_api& coreDev();

} // namespace dwe::ui::rmlui_table
