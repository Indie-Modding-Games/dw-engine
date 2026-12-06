#pragma once

#include <SessionSystem.hpp>

#include <utility>

namespace dwe::session {

// A session system made of parts that the menus and the other adapters reach one by one: it owns
// them as one Parts struct, built in place, and hands them out through parts().
template <class Parts>
class SystemParts : public SessionSystem {
public:
  template <class Self>
  [[nodiscard]] auto& parts(this Self& self) {
    return std::forward_like<Self&>(self.SystemParts::parts_);
  }

protected:
  template <class... Args>
  explicit SystemParts(std::in_place_t /*unused*/, Args&&... args)
      : parts_(std::forward<Args>(args)...) {}

private:
  Parts parts_;
};

} // namespace dwe::session
