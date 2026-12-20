-- The carer's level, its score and its bar (carer.state(), apps/docs/reference/poop-care.md), as
-- the cleanup HUD and the achievements screen show them. The document holds the elements
-- level-name, level-score and bar-fill, links this script and calls
-- carer_level.draw(document, state) with a state that is not nil.

carer_level = {}

function carer_level.draw(document, state)
  document:get("level-name"):set_text(t(state.level_key))
  document:get("level-score"):set_text(t("poop_care.bar.score", { score = state.score }))
  document:get("bar-fill"):set_property("width", string.format("%d%%", state.progress))
end
