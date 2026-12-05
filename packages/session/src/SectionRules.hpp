#pragma once

#include <CoreError.hpp>
#include <Ruleset.hpp>
#include <SessionSystem.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::session {

// The check of a section its reader parses: the section is refused when it does not read.
template <class Read>
ruleset::SectionCheck checkWith(Read read) {
  return [read](const ruleset::Section& section) -> core::Result<void> {
    if (auto parsed = read(section); !parsed) {
      return std::unexpected{parsed.error()};
    }
    return {};
  };
}

template <class Rules>
struct SectionRulesDesc {
  std::string_view section;
  core::Result<Rules> (*read)(const ruleset::Section&) = nullptr;
};

// The rules a system reads from one ruleset section the ruleset may leave out: none while it does.
template <class Rules>
class SectionRules {
public:
  explicit SectionRules(SectionRulesDesc<Rules> desc) : desc_{desc} {}

  [[nodiscard]] ruleset::SectionChecks checks() const {
    return {{std::string{desc_.section}, checkWith(desc_.read)}};
  }

  core::Result<void> read(const ruleset::Ruleset& rules) {
    const ruleset::Section* section = rules.section(desc_.section);
    if (section == nullptr) {
      rules_.reset();
      return {};
    }
    auto read = desc_.read(*section);
    if (!read) {
      return std::unexpected{read.error()};
    }
    rules_ = std::move(*read);
    return {};
  }

  [[nodiscard]] const std::optional<Rules>& get() const { return rules_; }

private:
  SectionRulesDesc<Rules> desc_;
  std::optional<Rules> rules_;
};

// A session system whose rules are one optional section: the base checks and reads it, and a
// ruleset without it leaves the system without rules.
template <class Rules>
class SectionSystem : public SessionSystem {
public:
  [[nodiscard]] ruleset::SectionChecks sectionChecks() const override { return rules_.checks(); }
  core::Result<void> readRules(const ruleset::Ruleset& rules) override {
    return rules_.read(rules);
  }

protected:
  explicit SectionSystem(SectionRulesDesc<Rules> desc) : rules_{desc} {}

  [[nodiscard]] const std::optional<Rules>& sectionRules() const { return rules_.get(); }

private:
  SectionRules<Rules> rules_;
};

} // namespace dwe::session
