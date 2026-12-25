# Quality of life

Small engine improvements that save the player trips through the menus. Each one is an option, on by default, that
the options page leaves out: the developer menu's [more options](../modules/apps/game.md#more-options) turn it off
(saved in the user's settings). None changes a rule of the original: they only show what the game already knows, or
reach it faster.

## Care menu

Option `care_menu`. The `care` action (C, the pad's D-pad up) opens a short list over the field with only what the
partner needs now, the most urgent first: hunger, sleep, the toilet, tiredness, injury, sickness, low HP, low MP and a
scold that would count. Like the island map, it holds the field while open (no encounter starts under it).

- **Order.** The urgent rows come first, then the rest. In each group the needs with a deadline go by how soon they
  do lasting harm (`game::partner::needDeadlinesOf`, the same ranking as the stacked bubble), ties in the original
  bubble's order; then low HP and MP, the needs without a deadline, and the scold. So an urgent low HP row sits above
  a hunger that is not urgent yet. `screens::careMenuViewOf` builds it; the UI only draws it.
- **Urgent.** A need that does harm within the next game hour, sickness and low HP. While one is urgent the HUD
  shows a small badge over the menu button; a click opens the menu.
- **Rows.** Hunger opens the bag on food, injury and sickness on medicine, low HP and MP on the items that heal them
  (`partner_menu.filter`; the kinds come from each item's effect, `screens::careKindsOf`). The scold row scolds.
  Sleep, the toilet and tiredness only explain what to do.

It opens where the island map could open: on the field, the game running, no menu or scene in the way.

## Care bubbles

Option `care_bubbles`. The partner's bubble also shows low HP and low MP (below 30% of the maximum), with the battle's
heart for HP and its MP orb for MP, so the two never look alike, and a "!" while a scold would count more (`MoodState::scoldBoost`). They come after
the original's needs and take turns with them, or join the stacked bubble.

## Sprint

Option `sprint`. Holding the `sprint` action (Left Alt, the pad's right trigger) while running moves the player 1.4
times as fast (`SprintSpeedFactor`). Walking (Shift) wins over it. Only the local player sprints: in co-op the
guests' commands do not carry it.

## Battle bag filter

Option `battle_bag_filter`. In a battle the bag lists only the items the battle can use (`bag.slot.<i>.usable`, the
item's battle colour), packed together. Off, it lists the whole bag as the original does.

## HP and MP in the menu

Option `menu_vitals`. The field menu (Tab, the pad's triangle button) shows the partner's HP and MP in a small box
under its own: each pool's icon, current/max and a bar. It reads the field HUD's pools (`hud.pool.<i>.value` and
`.max`, `partner.status()`) and follows them while the menu is open. Off, the menu is the original's alone.

## Farm bubble

Option `farm_bubble`. In File City a still bubble with Meat hangs over the meat farmer while a harvest waits, so the
player knows a talk will give Meat. It follows the farmer's own talk (script 207, section 11, which every layout of
the city reaches through NPC slot 6): a harvest waits once a day has passed since the last Meat (variable 31), or
before the first talk, which gives Meat at once (none of triggers 74, 225 and 246 set). It hides while a script runs,
so it never hangs over the farmer's dialogue. `FarmBubble.hpp` decides it and publishes `hud.farm.*`; the HUD draws it
(`field.farm_bubble()`).
