#pragma once

#include <DpScale.hpp>

#include "split_layout/split_layout.hpp"
#include "whole_words.hpp"

namespace dwe::ui {

// How the documents are laid out: the size the shown ones ask for, and the passes they get every
// frame, which are the DS format's halves and the texts that break only between words (the
// minimap's name).
struct DocumentLayout {
  UiFit fit = menuFit();
  SplitLayout split;
  WholeWords wholeWords;
};

} // namespace dwe::ui
