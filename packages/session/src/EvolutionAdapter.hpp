#pragma once

#include <EvolutionActions.hpp>
#include <EvolutionCatalog.hpp>
#include <EvolutionHold.hpp>
#include <EvolutionRecord.hpp>
#include <EvolutionSources.hpp>
#include <EvolutionTables.hpp>
#include <SessionSystem.hpp>

#include <optional>
#include <utility>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::session {

class StoryAdapter;

struct EvolutionAdapterDesc {
  // The mounted packs, for the tables and the map table; they must outlive the adapter.
  const assets::VirtualFileSystem* files = nullptr;
  // Tables already built (tests); otherwise they are read once from the ruleset's tables.
  std::optional<game::evolution::EvolutionTables> tables;
  // The story, which owns the raised forms as triggers 0x200 + number (setDigimonRaised); it must
  // outlive the adapter. Without it (tests of the adapter alone) the evolution state keeps them.
  StoryAdapter* story = nullptr;
};

// Glues the evolution system to the partner (apps/docs/reference/evolution.md): fills its inputs
// from the partner, checks it on the clock's hours and on the partner's events, applies what it
// decides and saves its state.
class EvolutionAdapter final : public SessionSystem {
public:
  explicit EvolutionAdapter(EvolutionAdapterDesc desc);

  [[nodiscard]] ruleset::SectionChecks sectionChecks() const override;
  core::Result<void> readRules(const ruleset::Ruleset& rules) override;
  core::Result<void> addSaveSections(game::save::SaveSections& sections) override;
  core::Result<void> startNewGame(GameSession& session) override;
  void tick(GameSession& session, const ruleset::ClockAdvance& advance) override;
  void routePartnerEvent(GameSession& session, const game::partner::PartnerEvent& event) override;
  void afterPraiseOrScold(GameSession& session, const PraiseOrScold& event) override;
  void afterWakeUp(GameSession& session) override;
  void afterLoad(GameSession& session) override;

  template <class Self> [[nodiscard]] auto& catalog(this Self& self) {
    return std::forward_like<Self&>(self.catalog_);
  }
  template <class Self> [[nodiscard]] auto& record(this Self& self) {
    return std::forward_like<Self&>(self.record_);
  }
  template <class Self> [[nodiscard]] auto& hold(this Self& self) {
    return std::forward_like<Self&>(self.hold_);
  }
  template <class Self> [[nodiscard]] auto& sources(this Self& self) {
    return std::forward_like<Self&>(self.sources_);
  }
  template <class Self> [[nodiscard]] auto& actions(this Self& self) {
    return std::forward_like<Self&>(self.actions_);
  }

private:
  EvolutionCatalog catalog_;
  EvolutionRecord record_;
  EvolutionHold hold_;
  EvolutionSources sources_;
  EvolutionActions actions_;
};

} // namespace dwe::session
