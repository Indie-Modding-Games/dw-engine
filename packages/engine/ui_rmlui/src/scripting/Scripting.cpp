#include "scripting/Scripting.hpp"

#include <utility>

#include "code_trust.hpp"

namespace dwe::ui {

Scripting::Scripting(script::ScriptVm& vm, ScriptHost host, CodeTrust& trust, const HostLog& log)
    : runner_{vm, log}, api_{vm, std::move(host)}, trust_{&trust}, log_{&log} {}

} // namespace dwe::ui
