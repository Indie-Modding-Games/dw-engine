#include <EntryId.hpp>
#include <NativeUiContract.hpp>
#include <UiContract.hpp>

#include <doctest/doctest.h>
#include <dwe_ui_contract.h>

#include <cstddef>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>

namespace dwe::contract {
namespace {

std::span<const dwe_ui_entry_desc> descriptors() {
  return {dwe_ui_contract_table.entries, dwe_ui_contract_table.entry_count};
}

std::span<const ui::UiContractEntry> gameEntries() {
  return gameUiContract().subspan(ui::nativeUiContract().size());
}

const dwe_ui_entry_desc* descriptorOf(EntryId id) {
  for (const dwe_ui_entry_desc& desc : descriptors()) {
    if (desc.entry == static_cast<std::uint16_t>(id)) {
      return &desc;
    }
  }
  return nullptr;
}

} // namespace

static_assert(sizeof(dwe_ui_key) == 8);
static_assert(offsetof(dwe_ui_entry_desc, name) == 16);

TEST_CASE("every entry of the game's contract has one descriptor with its screen, kind and name") {
  CHECK(dwe_ui_contract_table.size == sizeof(dwe_ui_contract));
  CHECK(dwe_ui_contract_table.hash == ContractHash);
  REQUIRE(descriptors().size() == gameEntries().size());
  std::set<std::tuple<std::string_view, int, std::string_view>> described;
  std::uint16_t previous = 0;
  for (const dwe_ui_entry_desc& desc : descriptors()) {
    CHECK(desc.entry > previous);
    previous = desc.entry;
    REQUIRE(desc.screen < dwe_ui_contract_table.screen_count);
    described.emplace(dwe_ui_contract_table.screens[desc.screen], desc.kind, desc.name);
  }
  for (const ui::UiContractEntry& entry : gameEntries()) {
    CHECK_MESSAGE(described.contains({entry.screen, static_cast<int>(entry.kind), entry.name}),
                  std::string{entry.name});
  }
}

TEST_CASE("an entry id names its entry and a key holds an entry and three indices") {
  const dwe_ui_entry_desc* revision = descriptorOf(EntryId::SettingHudRevision);
  REQUIRE(revision != nullptr);
  CHECK(std::string_view{revision->name} == "hud.revision");
  CHECK(revision->kind == DWE_UI_K_SETTING);
  CHECK(revision->index_count == 0);
  const dwe_ui_entry_desc* pool = descriptorOf(EntryId::SettingPartnerPoolNId);
  REQUIRE(pool != nullptr);
  CHECK(pool->index_count == 2);
  CHECK(pool->index_max[0] == 2);
  CHECK(pool->value_kind == DWE_UI_V_ANY);
  const dwe_ui_key key{.entry = pool->entry, .index = {1, 0, 0}};
  CHECK(key.entry == static_cast<std::uint16_t>(EntryId::SettingPartnerPoolNId));
}

TEST_CASE("queries and actions are left out of the T0 profile and answered on demand") {
  for (const dwe_ui_entry_desc& desc : descriptors()) {
    if (desc.kind == DWE_UI_K_QUERY || desc.kind == DWE_UI_K_ACTION) {
      CHECK((desc.tiers & DWE_UI_TIER_T0) == 0);
      CHECK(desc.rate == DWE_UI_RATE_DEMAND);
    }
  }
}

} // namespace dwe::contract
