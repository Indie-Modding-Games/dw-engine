#pragma once

#include <string>
#include <string_view>

#include "texts.hpp"

namespace dwe::app::first_run {

// The first start's centred panel and the pieces both of its steps draw.
void beginPanel();
void textWrapped(const std::string& text);
void textDisabled(const std::string& text);
void drawHeader(const Texts& texts, std::string_view title, std::string_view intro);
void drawFooter(const Texts& texts, std::string_view hint);

} // namespace dwe::app::first_run
