-- The options page's graphics tab, in its order: descriptors of the UI API's options
-- (ui/api/options.lua says what each field holds and gathers the tabs).

option_list = option_list or {}
option_list.graphics = {
  {
    name = "graphics_preset",
    label = "pause_menu.graphics_preset",
    values = { "performance", "balanced", "quality" },
    texts = "pause_menu.graphics_preset",
    default = "quality",
    tab = "graphics",
    help = "pause_menu.help.graphics_preset",
  },
  {
    name = "auto_quality",
    label = "pause_menu.auto_quality",
    default = false,
    tab = "graphics",
    help = "pause_menu.help.auto_quality",
  },
  {
    name = "render_scale",
    label = "pause_menu.render_scale",
    values = { "100", "75", "50" },
    texts = "pause_menu.render_scale",
    default = "100",
    tab = "graphics",
    help = "pause_menu.help.render_scale",
  },
  {
    name = "frame_limit",
    label = "pause_menu.frame_limit",
    values = { "off", "60", "30" },
    texts = "pause_menu.frame_limit",
    default = "off",
    tab = "graphics",
    help = "pause_menu.help.frame_limit",
  },
  -- Smooth motion: the characters and the camera glide between the original's frames (on by
  -- default; off draws them where each frame leaves them, as the original).
  {
    name = "smooth_motion",
    label = "pause_menu.smooth_motion",
    default = true,
    tab = "graphics",
    help = "pause_menu.help.smooth_motion",
    original = false,
  },
  -- HD scenery: the field's prerendered scenery drawn smooth at the window's resolution, with clean
  -- edges (on by default; off draws the original's pixels). Only the look changes: collisions,
  -- triggers and positions stay the original's. The title's options change it too.
  {
    name = "hd_scenery",
    label = "pause_menu.hd_scenery",
    default = true,
    tab = "graphics",
    help = "pause_menu.help.hd_scenery",
    original = false,
  },
  -- The maps drawn in layers: their pieces, lamps and water move, and what is near slides more than
  -- what is far as the camera moves (both on by default). The original has no counterpart.
  {
    name = "living_maps",
    label = "pause_menu.living_maps",
    default = true,
    tab = "graphics",
    help = "pause_menu.help.living_maps",
  },
  {
    name = "camera_depth",
    label = "pause_menu.camera_depth",
    default = true,
    tab = "graphics",
    help = "pause_menu.help.camera_depth",
  },
  -- Scenery quality: with HD scenery on, the background filtered smooth at the window's resolution
  -- or doubled once per map by the engine's upscaler first (upscaled, the default; cached between
  -- runs). It has no counterpart in the original, so it is always an improvement.
  {
    name = "scenery_quality",
    label = "pause_menu.scenery_quality",
    values = { "upscaled", "smooth" },
    texts = "pause_menu.scenery_quality",
    default = "upscaled",
    tab = "graphics",
    help = "pause_menu.help.scenery_quality",
  },
  -- Antialiasing: the scene drawn with 4x multisampling, smooth model outlines (on by default; off
  -- shows the hard edges the original draws).
  {
    name = "antialiasing",
    label = "pause_menu.antialiasing",
    default = true,
    tab = "graphics",
    help = "pause_menu.help.antialiasing",
    original = false,
  },
  -- Model textures: the models' textures in the field, in battle and in the menus' figures, doubled
  -- by the upscaler and filtered (upscaled, the default), filtered (smooth), or with the original's
  -- square texels (nearest).
  {
    name = "texture_filter",
    label = "pause_menu.texture_filter",
    values = { "upscaled", "smooth", "nearest" },
    texts = "pause_menu.texture_filter",
    default = "upscaled",
    tab = "graphics",
    help = "pause_menu.help.texture_filter",
    original = "nearest",
  },
  -- 3D characters: the characters some maps draw as flat prerendered pictures (the opening and the
  -- ending, the farm, the elder's house, the market stall) are drawn with their species' models
  -- (on by default; off draws the original's pictures). Only the look changes.
  {
    name = "model_characters",
    label = "pause_menu.model_characters",
    default = true,
    tab = "graphics",
    help = "pause_menu.help.model_characters",
    original = false,
    developer = true,
  },
  -- Widescreen pictures: in a window wider than 4:3 the title's pictures fill its sides with a
  -- blurred copy of themselves and the movies fill its width, their shape kept (on by default; off
  -- shows them in the original's 4:3 frame on black). Only the look changes.
  {
    name = "widescreen_pictures",
    label = "pause_menu.widescreen_pictures",
    default = true,
    tab = "graphics",
    help = "pause_menu.help.widescreen_pictures",
    original = false,
    developer = true,
  },
  -- Enhanced lighting: the time of day tints the scene (warm morning, orange dusk, blue night) and
  -- the lamps, fires and crystals painted in some maps light what is around them (on by default).
  {
    name = "enhanced_lighting",
    label = "pause_menu.enhanced_lighting",
    default = true,
    tab = "graphics",
    help = "pause_menu.help.enhanced_lighting",
    original = false,
  },
  -- Vivid colours: the scene's muted colours gain saturation, a gentle contrast and a soft glow
  -- around the brightest spots; the menus never change (on by default).
  {
    name = "vivid_colors",
    label = "pause_menu.vivid_colors",
    default = true,
    tab = "graphics",
    help = "pause_menu.help.vivid_colors",
    original = false,
  },
  -- Shadows: off, round (the original's round shadow under every character) or sun (the round one
  -- and a soft one the sun casts, turning and stretching with the clock, gone at night and in
  -- caves and houses; the default). The game applies it at once and saves it.
  {
    name = "shadows",
    label = "pause_menu.shadows",
    values = { "sun", "round", "off" },
    texts = "pause_menu.shadows",
    default = "sun",
    tab = "graphics",
    help = "pause_menu.help.shadows",
    original = "round",
  },
  -- Chibi style: the original game's models are chibi already; a model from elsewhere (a mod's, an
  -- imported one) that is not is drawn with the original's proportions, the drawing only: off or
  -- external models (the default).
  {
    name = "chibi_style",
    label = "pause_menu.chibi_style",
    values = { "off", "external" },
    texts = "pause_menu.chibi_style",
    default = "external",
    tab = "graphics",
    help = "pause_menu.help.chibi_style",
    original = "off",
    developer = true,
  },
  -- Weather: rain, storms, snow, fog, wind, clouds and sun on the island's outdoor maps (on by
  -- default; off shows every map as the original, which has no weather). It never changes a rule.
  {
    name = "weather",
    label = "pause_menu.weather",
    default = true,
    tab = "graphics",
    help = "pause_menu.help.weather",
    original = false,
  },
  -- Seasons: spring, summer, autumn and winter take turns every few game days, colouring the
  -- outdoor scenery, with petals or falling leaves and their own weather odds (on by default; off
  -- shows every map and rolls the weather exactly as without seasons). It never changes a rule.
  {
    name = "seasons",
    label = "pause_menu.seasons",
    default = true,
    tab = "graphics",
    help = "pause_menu.help.seasons",
    original = false,
  },
}
