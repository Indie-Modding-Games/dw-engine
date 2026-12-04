#pragma once

#include <dwe/session/curling_adapter.hpp>
#include <dwe/ui/ui.hpp>

#include <optional>
#include <string_view>

#include "curling_recruit_bar.hpp"

namespace dwe::app {

inline constexpr std::string_view CurlingHudDocument = "curling_hud";

// The match's document: the scores, the prompt, the power gauge, the hint page and the recruit bar
// (curling_recruit_bar.hpp, published when what it shows changed).
class CurlingHud {
public:
  // The UI must outlive this object.
  explicit CurlingHud(ui::Ui& ui) : ui_{&ui} {}

  void open();
  void update(const session::CurlingAdapter& curling);
  void close();

private:
  void updateRecruitBar(const session::CurlingAdapter& curling);

  ui::Ui* ui_;
  std::optional<CurlingRecruitView> publishedRecruit_;
};

} // namespace dwe::app
