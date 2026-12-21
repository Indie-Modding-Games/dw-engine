#pragma once

#include <UiBackendCalls.hpp>
#include <UiCommand.hpp>
#include <UiDrawList.hpp>
#include <UiEvent.hpp>
#include <UiTypes.hpp>
#include <UiValue.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::ui {

// The calls UiFrame forwards to the backend (Backend::frame).
class FrameCalls : public BackendCalls {
public:
  virtual bool handleEvent(const UiEvent& event) = 0;
  // The input of the tick is the host's (UiHost::input).
  virtual void tick(double seconds) = 0;
  virtual void update() = 0;
  // The draws of the last update, owned by the backend until its next one.
  [[nodiscard]] virtual UiDrawList drawList() const = 0;
  [[nodiscard]] virtual bool capturesInput() const = 0;
  [[nodiscard]] virtual bool hasModal() const = 0;
  virtual void setDirectionsFree(bool free) = 0;
  [[nodiscard]] virtual std::vector<std::string> promptActions() const = 0;
  [[nodiscard]] virtual std::optional<ScreenArea> editingField() const = 0;
  [[nodiscard]] virtual std::vector<UiCommand> takeCommands() = 0;
  [[nodiscard]] virtual UiValue reported(std::string_view name) const = 0;
  [[nodiscard]] virtual std::vector<UiCue> takeCues() = 0;
  virtual void setSetting(std::string_view name, UiValue value) = 0;
  [[nodiscard]] virtual UiValue setting(std::string_view name) const = 0;
  virtual std::size_t fireEvent(std::string_view event, const UiArguments& table) = 0;
};

} // namespace dwe::ui
