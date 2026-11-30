#include "problem_text.hpp"

#include <dwe/core/message.hpp>

#include <array>

#include "first_run_constants.hpp"
#include "first_run_text_keys.hpp"

namespace dwe::app::first_run {
namespace {

std::string withDetailsLogged(const Texts& tr, std::string_view key) {
  return core::formatMessage(SentencesTemplate, tr(key), tr(keys::DetailsLogged));
}

std::string withArgument(const Texts& tr, std::string_view key, std::string_view name,
                         const std::string& value) {
  const std::array arguments{localization::TextArgument{.name = name, .value = value}};
  return tr(key, arguments);
}

// dwx identify names the release (eu, jp, jp_rev1); the player reads which one it is.
std::string regionName(const Texts& tr, const std::string& release) {
  return tr.find(core::formatMessage(keys::RegionTemplate, release))
      .value_or(tr(keys::OtherRegionName));
}

} // namespace

std::string problemText(const Texts& tr, const content::DiscInstall& install) {
  const std::string& detail = install.detail();
  switch (install.problem()) {
  case content::InstallProblem::MissingFile:
    return withArgument(tr, keys::MissingFile, keys::FileArgument, detail);
  case content::InstallProblem::CannotRead:
    return withDetailsLogged(tr, keys::CannotRead);
  case content::InstallProblem::CueNeedsBin:
    return tr(keys::CueNeedsBin);
  case content::InstallProblem::NotTheGame:
    return tr(keys::NotTheGame);
  case content::InstallProblem::OtherRegion:
    return withArgument(tr, keys::OtherRegion, keys::RegionArgument, regionName(tr, detail));
  case content::InstallProblem::ExtractFailed:
    return withDetailsLogged(tr, keys::ExtractFailed);
  case content::InstallProblem::NoTool:
    return withDetailsLogged(tr, keys::NoTool);
  case content::InstallProblem::None:
    break;
  }
  return {};
}

} // namespace dwe::app::first_run
