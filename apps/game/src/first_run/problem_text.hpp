#pragma once

#include <dwe/content/disc_install.hpp>

#include <string>

#include "texts.hpp"

namespace dwe::app::first_run {

// Why an install failed, in the player's language; empty when nothing went wrong.
[[nodiscard]] std::string problemText(const Texts& tr, const content::DiscInstall& install);

} // namespace dwe::app::first_run
