#pragma once

#include <CoreError.hpp>
#include <SessionSystem.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <string_view>

// Story state for packs beyond the original's triggers and variables
// (apps/docs/modding/story.md#pack-registers-and-recruits): wide registers and the species that
// joined the city by id. Its save section is `story_pack`; a save without it starts empty.
namespace dwe::session {

namespace story_pack_api {
inline constexpr std::string_view WideRegister = "wreg";
inline constexpr std::string_view SetWideRegister = "set_wreg";
inline constexpr std::string_view Recruited = "recruited";
inline constexpr std::string_view SetRecruited = "set_recruited";
// The extended dialect's register orders (packages/formats: ScriptDialect::Extended).
inline constexpr std::string_view CopyWideRegister = "copy_wreg";
inline constexpr std::string_view AddToWideRegister = "add_to_wreg";
inline constexpr std::string_view ReduceWideRegister = "reduce_wreg";
inline constexpr std::string_view StorePartnerSpeciesWide = "store_partner_species_wide";
// Not an op: the partner's species id, which a pack's species has where it has no number.
inline constexpr std::string_view PartnerSpecies = "partner_species";
} // namespace story_pack_api

inline constexpr std::size_t WideRegisterCount = 64;
// The first registers are saved; the rest are scratch and start at 0 on every load.
inline constexpr std::size_t SavedWideRegisters = 16;

class StoryPackState final : public SessionSystem {
public:
  static constexpr std::string_view SaveName = "story_pack";

  StoryPackState();
  ~StoryPackState() override;
  StoryPackState(const StoryPackState&) = delete;
  StoryPackState& operator=(const StoryPackState&) = delete;
  StoryPackState(StoryPackState&&) = delete;
  StoryPackState& operator=(StoryPackState&&) = delete;

  core::Result<void> addSaveSections(game::save::SaveSections& sections) override;
  core::Result<void> startNewGame(GameSession& session) override;

  [[nodiscard]] core::Result<std::int64_t> wide(std::int64_t index) const;
  core::Result<void> setWide(std::int64_t index, std::int64_t value);

  [[nodiscard]] bool recruited(std::string_view species) const;
  void setRecruited(std::string_view species, bool recruited);
  [[nodiscard]] const std::set<std::string, std::less<>>& recruits() const { return recruits_; }

private:
  class Serializer;

  void clear();

  std::array<std::int32_t, WideRegisterCount> wide_{};
  std::set<std::string, std::less<>> recruits_;
  std::unique_ptr<Serializer> serializer_;
};

} // namespace dwe::session
