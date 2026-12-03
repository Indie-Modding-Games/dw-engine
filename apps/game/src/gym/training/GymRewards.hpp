#pragma once

#include <dwe/game/gym/brain_learning.hpp>
#include <dwe/game/gym/course_flow.hpp>
#include <dwe/session/gym_field_ports.hpp>

#include <vector>

#include "GymScreenDesc.hpp"

namespace dwe::app {

// trn_reward.c: TRN_awardBrainsTrainingGains: new orders, or else maybe a move (TRN_tryLearnMove),
// as the lines of the box under the stats.
void teachBrains(const GymScreenDesc& desc, session::GymFieldPorts& ports,
                 const game::gym::BrainLearning& learning, const game::gym::Award& award,
                 std::vector<GymNotice>& notices);

} // namespace dwe::app
