#pragma once

#include <Ui.hpp>

#include <optional>
#include <string>
#include <string_view>

#include "GymScreenDesc.hpp"
#include "commands/SharedCommandTargets.hpp"
#include "gym_batch.hpp"

namespace dwe::app {

// A batch of gym sessions with its box, the shared yes/no one: the question when the partner needs
// something between two sessions, and the notice when it cannot train any more.
class GymBatchBox final : public DialogAnswerTarget {
public:
  // `desc` must outlive this object.
  explicit GymBatchBox(const GymScreenDesc& desc) : desc_(&desc) {}

  [[nodiscard]] GymBatch& batch() { return batch_; }
  // Once per frame between two sessions: the course to start now (GymBatch::next), after showing
  // what the batch has to say.
  [[nodiscard]] std::optional<std::string> next(const GymBatchMoment& moment);
  bool answerDialog(const ui::UiValue& answer) override;

private:
  // `text` over the names of what the partner shows and the count of sessions.
  void show(std::string_view text, const game::partner::Conditions& shows, bool question);
  void hide();

  const GymScreenDesc* desc_;
  GymBatch batch_;
  bool shown_ = false;
};

} // namespace dwe::app
