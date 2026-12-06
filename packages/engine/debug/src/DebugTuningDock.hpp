#pragma once

#include <DebugTuning.hpp>

#include <memory>

namespace dwe::debug {

class TuningPanel;

// The overlay's place for the tuning panel (R3.4): the game attaches what it tunes and its systems
// add their tabs. The panel opens from the Frame window or with the console command /tuning.
class TuningDock {
public:
  TuningDock();
  TuningDock(const TuningDock&) = delete;
  TuningDock& operator=(const TuningDock&) = delete;
  TuningDock(TuningDock&&) = delete;
  TuningDock& operator=(TuningDock&&) = delete;
  ~TuningDock();

  // Gives the panel the game's packs, ruleset store and clock.
  void attach(const TuningTarget& target);

  // Adds a system's tab to the panel, after attach.
  void addTab(TuningTab tab);

  // Removes the panel before what it tunes goes; the panel stays open for the next attach.
  void detach();

  // Whether a panel is attached.
  [[nodiscard]] bool attached() const;

  // Opens the panel, now or once attach gives it one.
  void open();

  // The checkbox that opens and closes an attached panel.
  void drawToggle();

  // Builds the panel's window while it is attached and open.
  void draw();

private:
  std::unique_ptr<TuningPanel> panel_;
  bool open_ = false;
};

} // namespace dwe::debug
