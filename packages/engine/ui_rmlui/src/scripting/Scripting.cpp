#include "scripting/Scripting.hpp"

#include <utility>

namespace dwe::ui {

Scripting::Scripting(script::ScriptVm& vm, ScriptHost host, CodeTrust& trust)
    : runner_{vm}, api_{vm, std::move(host)}, trust_{&trust} {}

} // namespace dwe::ui
