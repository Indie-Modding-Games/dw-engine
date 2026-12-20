-- The carer section of the carer screen (care_achievements): the level and its bar, the next
-- level's reward, the clean streak and the Master Carer medal (game:master_carer, given at the
-- last level), as rows of the achievements' list with their card
-- (carer.state(), carer.next_reward(); apps/docs/reference/poop-care.md).

carer_overview = {}

-- A prize's things in one line: its items, its gifts, the bag, the title and the happiness.
function carer_overview.reward_text(reward)
  local parts = {}
  for _, item in ipairs(reward.items) do
    parts[#parts + 1] =
      t("poop_care.screen.reward_item", { count = item.count, name = t(item.name_key) })
  end
  if reward.gifts == 1 then
    parts[#parts + 1] = t("poop_care.screen.reward_gift")
  elseif reward.gifts > 1 then
    parts[#parts + 1] = t("poop_care.screen.reward_gifts", { count = reward.gifts })
  end
  if (reward.bits or 0) > 0 then
    parts[#parts + 1] = t("poop_care.screen.reward_bits", { count = reward.bits })
  end
  if (reward.bag_size or 0) > 0 then
    parts[#parts + 1] = t("poop_care.screen.reward_bag", { count = reward.bag_size })
  end
  if reward.title then
    parts[#parts + 1] = t("poop_care.screen.reward_title")
  end
  if reward.happiness > 0 then
    parts[#parts + 1] = t("poop_care.screen.reward_happiness", { count = reward.happiness })
  end
  return table.concat(parts, t("poop_care.screen.reward_separator"))
end

local function level_entry(state, reward)
  local top = state.next < 0
  return {
    id = "level",
    name = t(state.level_key),
    row_count = top and t("poop_care.bar.top") or string.format("%d/%d", state.score, state.next),
    count_text = top and t("poop_care.bar.top") or t("poop_care.bar.next", { next = state.next }),
    state = t("poop_care.bar.score", { score = state.score }),
    description = top and t("poop_care.screen.level_top")
      or t("poop_care.screen.level_desc", { next = state.next, level = t(reward.level_key) }),
    held = top,
    info = true,
    progress = state.score - state.level_from,
    goal = (not top) and (state.next - state.level_from) or nil,
  }
end

local function reward_entry(reward)
  return {
    id = "reward",
    name = t("poop_care.screen.next_reward"),
    row_count = t(reward.level_key),
    count_text = "",
    state = t("poop_care.bar.next", { next = reward.from }),
    description = carer_overview.reward_text(reward),
    held = false,
    info = true,
  }
end

local function streak_entry(state)
  local next = state.streak_next
  local entry = {
    id = "streak",
    name = t("poop_care.screen.streak"),
    row_count = next >= 0 and string.format("%d/%d", state.streak, next) or tostring(state.streak),
    count_text = "",
    state = t("poop_care.screen.count.streak", { days = state.streak }),
    description = t("poop_care.screen.streak_desc"),
    held = next < 0 and state.streak > 0,
    info = true,
  }
  if next >= 0 then
    entry.progress, entry.goal = state.streak, next
    entry.count_text = t("poop_care.screen.streak_next", { days = next })
  end
  return entry
end

local function medal_entry(state)
  local held = state.next < 0
  return {
    id = "medal",
    name = t("poop_care.medal.name"),
    row_count = "",
    count_text = "",
    state = t(held and "poop_care.screen.held" or "poop_care.screen.locked"),
    description = t("poop_care.screen.medal_desc"),
    held = held,
  }
end

function carer_overview.entries()
  local state = carer.state()
  if state == nil then
    return {}
  end
  local reward = carer.next_reward()
  local list = { level_entry(state, reward or { level_key = state.level_key }) }
  if reward ~= nil then
    list[#list + 1] = reward_entry(reward)
  end
  list[#list + 1] = streak_entry(state)
  list[#list + 1] = medal_entry(state)
  return list
end
