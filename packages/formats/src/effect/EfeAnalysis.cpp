#include <EfeAnalysis.hpp>

#include <algorithm>
#include <format>
#include <utility>

#include "EfeArgumentBinder.hpp"
#include "EfeDataCollector.hpp"

namespace dwe::formats::effect {

void EfeArgumentBinder::run() {
  collectBranchTargets();
  std::size_t known = 0;
  do {
    known = labels_.size();
    bindArguments();
  } while (known != labels_.size());
}

void EfeArgumentBinder::addLabel(std::int32_t target, std::uint32_t from) {
  const auto& in = scripts_->instructions;
  const bool atInstruction = std::ranges::binary_search(in, static_cast<std::uint32_t>(target), {},
                                                        &EfeInstruction::offset);
  if (target < 0 || !atInstruction) {
    analysis_->issues.push_back(std::format(
        "{:#06x}: goes to {:#06x}, which is not the start of an instruction", from, target));
    return;
  }
  labels_.insert(static_cast<std::uint32_t>(target));
}

void EfeArgumentBinder::collectBranchTargets() {
  for (const EfeInstruction& in : scripts_->instructions) {
    if (in.opcode == EfeOpcode::BranchIf || in.opcode == EfeOpcode::Jump ||
        in.opcode == EfeOpcode::Call) {
      addLabel(in.target, in.offset);
    }
  }
}

std::optional<std::size_t> EfeArgumentBinder::pop() {
  if (stack_.empty()) {
    return std::nullopt;
  }
  const auto top = stack_.back();
  stack_.pop_back();
  return top;
}

void EfeArgumentBinder::bindArguments() {
  const auto& instructions = scripts_->instructions;
  analysis_->arguments.assign(instructions.size(), {});
  stack_.clear();
  for (std::size_t i = 0; i < instructions.size(); ++i) {
    if (labels_.contains(instructions[i].offset)) {
      stack_.clear();
    }
    bindInstruction(i);
  }
}

void EfeArgumentBinder::bindInstruction(std::size_t i) {
  switch (scripts_->instructions[i].opcode) {
  case EfeOpcode::PushImmediate:
  case EfeOpcode::PushVariable:
  case EfeOpcode::PushAddress:
    stack_.emplace_back(i);
    break;
  case EfeOpcode::PopToVariable:
    analysis_->arguments[i].push_back(pop());
    break;
  case EfeOpcode::SubOp:
    bindSubOp(i);
    break;
  case EfeOpcode::Jump:
  case EfeOpcode::Call:
  case EfeOpcode::Return:
  case EfeOpcode::Stop:
  case EfeOpcode::Stop6:
  case EfeOpcode::Stop8:
    // What follows runs only from a label, or, after a call, with what the callee left on the
    // stack.
    stack_.clear();
    break;
  default:
    break;
  }
}

void EfeArgumentBinder::bindSubOp(std::size_t i) {
  const EfeInstruction& in = scripts_->instructions[i];
  auto& args = analysis_->arguments[i];
  const EfeSubOpSpec& spec = efeSubOp(in.subOp);
  args.resize(spec.args.size());
  for (std::size_t k = spec.args.size(); k-- > 0;) {
    args[k] = pop();
  }
  for (std::size_t k = 0; k < spec.args.size(); ++k) {
    const auto address = baseAddress(args[k]);
    if (spec.args[k].kind == EfeArgKind::Code && address) {
      addLabel(*address, in.offset);
    }
  }
}

std::optional<std::int32_t> EfeArgumentBinder::baseAddress(std::optional<std::size_t> push) const {
  if (!push) {
    return std::nullopt;
  }
  const EfeInstruction& in = scripts_->instructions[*push];
  if (in.opcode != EfeOpcode::PushAddress || in.variable.space != EfeSpace::Base) {
    return std::nullopt;
  }
  return in.variable.offset;
}

std::optional<std::int32_t> EfeArgumentBinder::immediate(std::optional<std::size_t> push) const {
  if (!push || scripts_->instructions[*push].opcode != EfeOpcode::PushImmediate) {
    return std::nullopt;
  }
  return scripts_->instructions[*push].value;
}

std::optional<std::int32_t> EfeArgumentBinder::moduloRange(std::optional<std::size_t> push) const {
  const auto& instructions = scripts_->instructions;
  if (!push || instructions[*push].opcode != EfeOpcode::PushVariable) {
    return std::nullopt;
  }
  const EfeInstruction& pushed = instructions[*push];
  for (std::size_t i = *push; i > 0 && !labels_.contains(instructions[i].offset); --i) {
    const EfeInstruction& in = instructions[i - 1];
    const bool writes =
        (in.opcode == EfeOpcode::ApplyOperator || in.opcode == EfeOpcode::PopToVariable ||
         in.opcode == EfeOpcode::PushAddress) &&
        in.variable == pushed.variable;
    if (in.opcode == EfeOpcode::Call || (writes && in.opcode != EfeOpcode::ApplyOperator)) {
      return std::nullopt;
    }
    if (!writes) {
      continue;
    }
    const bool modulo = in.op == EfeOperator::Modulo && in.width == pushed.width && i >= 2 &&
                        !labels_.contains(in.offset) &&
                        instructions[i - 2].opcode == EfeOpcode::LoadImmediate &&
                        instructions[i - 2].value > 0;
    return modulo ? std::optional<std::int32_t>{instructions[i - 2].value} : std::nullopt;
  }
  return std::nullopt;
}

core::Result<EfeAnalysis> analyzeEfeScripts(std::span<const std::byte> payload,
                                            const EfeHeader& header, const EfeScripts& scripts) {
  if (std::cmp_greater(header.startScript, payload.size())) {
    return core::fail("the data area runs past the payload");
  }
  EfeAnalysis analysis;
  EfeArgumentBinder binder{scripts, analysis};
  binder.run();
  EfeDataCollector{payload, static_cast<std::uint32_t>(header.startScript), binder, scripts,
                   analysis}
      .run();
  analysis.labels.assign(binder.labels().begin(), binder.labels().end());
  return analysis;
}

} // namespace dwe::formats::effect
