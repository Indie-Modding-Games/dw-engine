#pragma once

#include <Carer.hpp>
#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <SaveSections.hpp>

#include <string_view>
#include <utility>

namespace dwe::session {

// The save section of the carer record.
inline constexpr std::string_view PoopCareSaveName = "poop_care";

// The carer record (game::carer) and its `poop_care` save section; a save without the section
// starts at 0.
class PoopCareSave final : public game::save::SectionSerializer {
public:
  [[nodiscard]] core::Result<core::YamlNode> write() const override;
  core::Result<void> read(const core::YamlNode& state) override;
  core::Result<void> readMissing() override;

  template <class Self>
  [[nodiscard]] auto& record(this Self& self) {
    return std::forward_like<Self&>(self.record_);
  }

private:
  game::carer::CarerRecord record_;
};

} // namespace dwe::session
