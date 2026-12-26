#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::game::story {
class StoryState;
} // namespace dwe::game::story

namespace dwe::session {

class StoryAdapter;
class StoryLuaHost;

// Where the pieces of a map that face by a name look (a story patch's `faces`,
// apps/docs/modding/story.md#pieces-that-face-a-place). The answer comes from the story and the
// clock alone, so nothing of it is saved and the co-op players see the same.
class StoryFacings {
public:
  // The degrees a name faces, or nothing. Its function runs again when the game's minute changes
  // or a trigger does; one that fails faces nowhere, and the log says why once.
  std::optional<double> at(StoryLuaHost& host, const game::story::StoryState& state,
                           std::string_view name, std::int64_t minute);

  // How the story knows that the map shown has a piece of a name (story.shows_facing).
  void setShown(std::function<bool(std::string_view name)> shown) { shown_ = std::move(shown); }
  [[nodiscard]] bool shown(std::string_view name) const { return shown_ && shown_(name); }

private:
  struct Answer {
    std::int64_t minute = 0;
    std::size_t triggers = 0;
    std::optional<double> degrees;
    bool failed = false;
  };

  std::function<bool(std::string_view name)> shown_;
  std::map<std::string, Answer, std::less<>> answers_;
};

// The degrees a name faces at a minute of the game's clock, as the story says.
std::optional<double> facingOf(StoryAdapter& story, std::string_view name, std::int64_t minute);

} // namespace dwe::session
