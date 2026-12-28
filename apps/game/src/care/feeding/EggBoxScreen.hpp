#pragma once

#include <CommandId.hpp>
#include <FileSystem.hpp>
#include <GameSession.hpp>
#include <RouteTable.hpp>
#include <StoryScenes.hpp>
#include <Ui.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace dwe::app {

inline constexpr std::string_view EggBoxDocument = "egg_box";

// The egg box after a death (doo2.c: DOO2_openEggBox, DOO2_tickEggInput): the player takes the egg
// the partner is reborn from, one per baby of the rebirth, and the story goes on once one is taken.
// The document grows and shrinks the box (ui/egg_box/logic.lua) and lists the eggs: a base egg's
// drawn icon, or the shared egg painted by the egg's skin (paintEggIconSheet).
class EggBoxScreen {
public:
  // The session, the UI and the files must outlive the screen.
  EggBoxScreen(session::GameSession& session, ui::Ui& ui, const assets::VirtualFileSystem& files);

  // Takes the story's EggBox screen and opens the box; false for any other screen.
  bool take(const session::StoryScreenRequest& request, const session::StoryScenes& scenes);
  static constexpr std::string_view Name = "egg_box";
  // The document's commands while the box is open: a move plays its sound, a choice takes the egg
  // and the box closes once the document says it has shrunk away.
  static constexpr auto routes() {
    using contract::CommandId;
    using S = EggBoxScreen;
    return routing::commands(
        routing::on<CommandId::EggBoxMove>(&S::move, routing::when<&S::open>),
        routing::on<CommandId::EggBoxChoose>(&S::choose, routing::when<&S::open>),
        routing::on<CommandId::EggBoxClosed>(&S::closed, routing::when<&S::open>));
  }
  void move();
  void choose(const ui::UiValue& egg);
  void closed();
  // Tells the story the egg taken and closes its screen, once.
  void update(session::StoryScenes& scenes);
  // The box waits for the player's egg.
  [[nodiscard]] bool open() const { return open_; }

private:
  void playSound(const std::optional<session::StorySceneSound>& sound) const;
  // The generated icons of the eggs with a skin, published as each egg's icon.
  void publishLooks(std::span<const game::partner::RebirthEgg> eggs);

  session::GameSession* session_;
  ui::Ui* ui_;
  const assets::VirtualFileSystem* files_;
  std::optional<session::StoryEggBoxRules> sounds_;
  std::size_t eggs_ = 0;
  bool open_ = false;
  bool over_ = false;
  std::optional<std::size_t> chosen_;
};

} // namespace dwe::app
