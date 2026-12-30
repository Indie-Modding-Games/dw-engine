#include <SaveSettings.hpp>
#include <SessionCare.hpp>
#include <SessionField.hpp>
#include <SessionMessages.hpp>
#include <SessionParts.hpp>
#include <SessionProgress.hpp>
#include <SessionRuleBook.hpp>
#include <SessionSaves.hpp>
#include <SessionSlotNames.hpp>

#include <cmath>
#include <utility>

namespace dwe::session {

namespace {

using messages::formatMessage;

// The slot list's label of a save: the partner's species, then the map.
constexpr std::string_view LabelSeparator = " ";

std::chrono::sys_seconds descNow(const SessionDesc& desc) {
  return desc.wallClock ? desc.wallClock() : std::chrono::sys_seconds{};
}

game::save::SaveSummary summaryOf(const SessionParts& parts,
                                  const std::optional<game::save::SlotId>& home,
                                  const std::optional<FieldPlace>& place) {
  const SessionState& state = *parts.state;
  const PlayerNames& names = parts.progress->names();
  const game::randomizer::RunSettings& run = state.randomizer.settings();
  return {.slot = home ? slotName(*home) : std::string{},
          .tamer = names.tamer,
          .species = state.partner.state().species,
          .nickname = names.partner,
          .map = place ? place->map : std::string{},
          .mode = state.mode.id,
          .randomizer = run.active() ? game::randomizer::runCode(run) : std::string{}};
}

game::save::SaveHeader headerOf(const SessionParts& parts,
                                const std::optional<game::save::SlotId>& home,
                                std::chrono::sys_seconds created) {
  const std::optional<FieldPlace> place = parts.state->continuePlace();
  game::save::SaveSummary summary = summaryOf(parts, home, place);
  std::string label = summary.species;
  if (place) {
    label += LabelSeparator;
    label += place->map;
  }
  return {.gameVersion = parts.desc.gameVersion,
          .rulesetId = parts.rules->store().current().id(),
          .created = created,
          .updated = descNow(parts.desc),
          .playSeconds = static_cast<std::int64_t>(std::floor(parts.progress->playSeconds())),
          .label = std::move(label),
          .summary = std::move(summary),
          .autosaveReasons = {}};
}

} // namespace

SessionSaves::SessionSaves(SessionParts& parts)
    : parts_(&parts), serializers_(*parts.state, parts.desc.files) {}

core::Result<void> SessionSaves::open() {
  const SessionDesc& desc = parts_->desc;
  if (desc.storage != nullptr) {
    auto settings = game::save::loadSaveSettings(*desc.files);
    if (!settings) {
      return core::fail(formatMessage(messages::SaveSettingsFailed, settings.error().message));
    }
    slots_.emplace(*desc.storage, *settings);
  }
  if (auto added = serializers_.addTo(sections_); !added) {
    return added;
  }
  for (const std::unique_ptr<SessionSystem>& system : desc.systems) {
    if (auto added = system->addSaveSections(sections_); !added) {
      return added;
    }
  }
  return {};
}

void SessionSaves::startPlaythrough() {
  last_.file = {};
  last_.file.header.created = descNow(parts_->desc);
  homeSlot_.reset();
  last_.recovery = {};
}

core::Result<void> SessionSaves::load(game::save::SlotId slot, bool fromBackup) {
  if (!slots_) {
    return core::fail(std::string{messages::NoStorage});
  }
  auto file = fromBackup ? slots_->loadBackup(slot) : slots_->load(slot);
  if (!file) {
    const std::string name =
        fromBackup ? game::save::slotBackupName(slot) : game::save::slotFileName(slot);
    return core::fail(formatMessage(messages::LoadFailed, name, file.error().message));
  }
  if (auto loaded = loadFile(*file); !loaded) {
    return loaded;
  }
  if (slot.kind == game::save::SlotKind::Manual) {
    homeSlot_ = slot;
  }
  last_.recovery.find(*slots_, last_.file.header.created);
  return {};
}

core::Result<void> SessionSaves::loadFile(const game::save::SaveFile& file) {
  if (auto selected = parts_->rules->select(file.header.rulesetId); !selected) {
    return selected;
  }
  SessionState& state = *parts_->state;
  state.playing = false;
  if (auto read = sections_.read(file); !read) {
    return read;
  }
  parts_->field->dropUnmountedPlace();
  last_.file = file;
  homeSlot_ = manualSlotFromName(file.header.summary.slot);
  parts_->progress->restart(
      {.tamer = file.header.summary.tamer, .partner = file.header.summary.nickname},
      static_cast<double>(file.header.playSeconds));
  parts_->care->forgetEvents();
  state.playing = true;
  for (const std::unique_ptr<SessionSystem>& system : parts_->desc.systems) {
    system->afterLoad(*parts_->owner);
  }
  parts_->hooks.loaded();
  return {};
}

core::Result<game::save::SaveFile> SessionSaves::saveFile() const {
  if (!parts_->state->playing) {
    return core::fail(std::string{messages::NoPartner});
  }
  game::save::SaveFile file = last_.file;
  file.header = headerOf(*parts_, homeSlot_, last_.file.header.created);
  if (auto written = sections_.write(file); !written) {
    return std::unexpected{written.error()};
  }
  return file;
}

std::optional<game::save::SavedSection> SessionSaves::takeUnreadSection(std::string_view name) {
  if (sections_.version(name) != 0) {
    return std::nullopt;
  }
  const auto found = last_.file.sections.find(name);
  if (found == last_.file.sections.end()) {
    return std::nullopt;
  }
  game::save::SavedSection section = std::move(found->second);
  last_.file.sections.erase(found);
  return section;
}

core::Result<void> SessionSaves::save(game::save::SlotId slot) {
  if (!slots_) {
    return core::fail(std::string{messages::NoStorage});
  }
  const std::optional<game::save::SlotId> previousHome = homeSlot_;
  if (slot.kind == game::save::SlotKind::Manual) {
    homeSlot_ = slot;
  }
  if (parts_->state->playing) {
    for (const std::unique_ptr<SessionSystem>& system : parts_->desc.systems) {
      system->beforeSave(*parts_->owner);
    }
  }
  auto file = saveFile();
  if (!file) {
    homeSlot_ = previousHome;
    return core::fail(
        formatMessage(messages::SaveFailed, game::save::slotFileName(slot), file.error().message));
  }
  if (auto saved = slots_->save(slot, *file); !saved) {
    homeSlot_ = previousHome;
    return core::fail(
        formatMessage(messages::SaveFailed, game::save::slotFileName(slot), saved.error().message));
  }
  last_.keep(*slots_, std::move(*file));
  return {};
}

core::Result<void>
SessionSaves::writeAutosave(game::save::SlotId slot,
                            const std::vector<game::save::AutosaveReason>& reasons) {
  const std::optional<game::save::SlotId> previousHome = std::exchange(homeSlot_, slot);
  auto file = saveFile();
  if (!file) {
    homeSlot_ = previousHome;
    return std::unexpected{file.error()};
  }
  file->header.autosaveReasons = game::save::autosaveReasonNames(reasons);
  if (auto written = slots_->save(slot, *file); !written) {
    homeSlot_ = previousHome;
    return written;
  }
  last_.keep(*slots_, std::move(*file));
  return {};
}

core::Result<std::optional<game::save::SlotId>>
SessionSaves::writeRecovery(game::save::SaveFile file) {
  if (!slots_) {
    return std::nullopt;
  }
  return last_.writeRecovery(*slots_, std::move(file));
}

} // namespace dwe::session
