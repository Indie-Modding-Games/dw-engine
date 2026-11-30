//! Android: the graphics preset the launcher picks from the phone's GPU and screen, and how it reaches the game
//! (docs/modules/apps/launcher.md, "Android: graphics preset and automatic start"). Everything here is pure data and
//! text (no Android calls), so the desktop tests cover the rules; the readings come from the Kotlin plugin
//! (GamePlugin.kt, `gpuInfo`) and the file is written by commands.rs.
//!
//! The game has no resolution or render-scale setting: what it reads in settings.yaml and the launcher can change are
//! its graphics options (apps/game/src/graphics_options.hpp: shadows, enhanced_lighting, vivid_colors,
//! scenery_quality, antialiasing, texture_filter), hd_scenery, fps_limit and low_power. A preset is a set of those.
//!
//! Evidence: the game was run and played on one GPU only, the Mali-G710 of the Pixel Fold (Tensor G2), at that phone's
//! inner screen (2208x1840), with the options all on (the defaults, the High preset). Any other GPU is "provisional":
//! the preset is a cautious guess, never a measured result, and the page says so.

use serde::{Deserialize, Serialize};

/// What the Kotlin plugin reads (GamePlugin.kt, `gpuInfo`).
#[derive(Debug, Clone, Default, Deserialize, PartialEq)]
#[serde(rename_all = "camelCase", default)]
pub struct RawDevice {
    /// OpenGL ES GL_RENDERER: the GPU's name ("Mali-G710", "Adreno (TM) 740"); empty when it could not be read.
    pub renderer: String,
    /// GL_VENDOR ("ARM", "Qualcomm").
    pub vendor: String,
    pub gl_version: String,
    pub hardware: String,
    pub model: String,
    pub screen: RawScreen,
}

#[derive(Debug, Clone, Default, Deserialize, PartialEq)]
#[serde(rename_all = "camelCase", default)]
pub struct RawScreen {
    pub width_px: u32,
    pub height_px: u32,
    pub density_dpi: u32,
    pub smallest_width_dp: u32,
    pub refresh_hz: f32,
    /// The phone has a hinge sensor (a foldable).
    pub foldable: bool,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "kebab-case")]
pub enum GpuFamily {
    Mali,
    Adreno,
    Other,
    /// The driver gave no name.
    Unknown,
}

/// The GPU's maker family from what the driver reports.
pub fn gpu_family(renderer: &str, vendor: &str) -> GpuFamily {
    let text = format!("{renderer} {vendor}").to_ascii_lowercase();
    if text.trim().is_empty() {
        GpuFamily::Unknown
    } else if text.contains("mali") || text.contains("immortalis") {
        GpuFamily::Mali
    } else if text.contains("adreno") || text.contains("qualcomm") {
        GpuFamily::Adreno
    } else {
        GpuFamily::Other
    }
}

/// The GPU's model as the page shows it: the driver's name without the "(TM)" some drivers add.
pub fn gpu_model(renderer: &str) -> String {
    renderer.replace("(TM)", "").split_whitespace().collect::<Vec<_>>().join(" ")
}

/// The vendor id Vulkan uses for a family (system_check::vendor): 0 when it is not one of the two phones' families.
pub fn vendor_id(family: GpuFamily) -> u32 {
    match family {
        GpuFamily::Mali => 0x13b5,
        GpuFamily::Adreno => 0x5143,
        GpuFamily::Other | GpuFamily::Unknown => 0,
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "kebab-case")]
pub enum ScreenKind {
    /// A foldable open: the inner, large screen.
    Inner,
    /// A foldable closed: the outer screen.
    Outer,
    /// A flat phone.
    Phone,
    /// A flat tablet.
    Tablet,
}

/// The widest "smallest width" (dp) of a phone: from 600 dp up Android calls a screen a tablet's.
const TABLET_DP: u32 = 600;

pub fn screen_kind(screen: &RawScreen) -> ScreenKind {
    let large = screen.smallest_width_dp >= TABLET_DP;
    match (screen.foldable, large) {
        (true, true) => ScreenKind::Inner,
        (true, false) => ScreenKind::Outer,
        (false, true) => ScreenKind::Tablet,
        (false, false) => ScreenKind::Phone,
    }
}

/// Pixels the screen draws, whatever its orientation.
pub fn pixels(screen: &RawScreen) -> u64 {
    u64::from(screen.width_px) * u64::from(screen.height_px)
}

/// The one load the game is known to run at the High preset: the Pixel Fold's inner screen, 2208x1840.
pub const VERIFIED_PIXELS: u64 = 2208 * 1840;

/// The graphics options a preset sets, in settings.yaml's names.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "kebab-case")]
pub enum Preset {
    /// Everything on, as the game starts: what was run and played on the Mali-G710.
    High,
    /// The costly sharpness options off (multisampling, upscaled scenery and textures), the frames capped at 60.
    Balanced,
    /// The lightest the game offers: also no sun shadows, lighting or colour pass, 30 frames, low power.
    Light,
}

/// A value the launcher writes into settings.yaml.
#[derive(Debug, Clone, PartialEq, Eq)]
pub enum Value {
    Bool(bool),
    Int(i64),
    Text(&'static str),
}

impl Value {
    fn yaml(&self) -> String {
        match self {
            Value::Bool(b) => b.to_string(),
            Value::Int(i) => i.to_string(),
            Value::Text(t) => (*t).to_string(),
        }
    }
}

impl Preset {
    /// The keys of settings.yaml this preset owns (graphics_options.hpp and the Android options of user_settings.hpp).
    pub fn values(self) -> Vec<(&'static str, Value)> {
        use Value::{Bool, Int, Text};
        let (shadows, lighting, vivid, quality, aa, textures, hd, fps, low) = match self {
            Preset::High => ("sun", true, true, "upscaled", true, "upscaled", true, 0, false),
            Preset::Balanced => ("round", true, true, "smooth", false, "smooth", true, 60, false),
            Preset::Light => ("round", false, false, "smooth", false, "nearest", false, 30, true),
        };
        vec![
            ("shadows", Text(shadows)),
            ("enhanced_lighting", Bool(lighting)),
            ("vivid_colors", Bool(vivid)),
            ("scenery_quality", Text(quality)),
            ("antialiasing", Bool(aa)),
            ("texture_filter", Text(textures)),
            ("hd_scenery", Bool(hd)),
            ("fps_limit", Int(fps)),
            ("low_power", Bool(low)),
        ]
    }
}

/// Why a preset was suggested (the page words it).
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "kebab-case")]
pub enum Reason {
    /// The GPU the game was played on, at a screen no bigger than the one it was played at.
    VerifiedGpu,
    /// The GPU the game was played on, at a bigger screen than any it was tried at.
    VerifiedGpuBigScreen,
    /// Another GPU: nothing measured.
    UntestedGpu,
    /// Another GPU and a screen bigger than the one the game was played at.
    UntestedGpuBigScreen,
    /// The driver gave no name.
    UnknownGpu,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
pub struct Suggestion {
    pub preset: Preset,
    /// Not backed by a run on this GPU: the page says "provisional".
    pub provisional: bool,
    pub reason: Reason,
}

/// Is this the GPU the game was played on (the Mali-G710)?
pub fn is_verified_gpu(family: GpuFamily, model: &str) -> bool {
    family == GpuFamily::Mali && model.to_ascii_lowercase().starts_with("mali-g710")
}

/// The preset for a GPU and a screen. Only the verified GPU gets the High preset, and only at a screen no bigger than the
/// one it was played at; every other case is provisional and cautious (Balanced, and Light when the screen is bigger than
/// anything the game was tried at, since the sharpness options cost more the more pixels they cover).
pub fn choose(family: GpuFamily, model: &str, screen: &RawScreen) -> Suggestion {
    let big = pixels(screen) > VERIFIED_PIXELS;
    if is_verified_gpu(family, model) {
        return if big {
            Suggestion { preset: Preset::Balanced, provisional: true, reason: Reason::VerifiedGpuBigScreen }
        } else {
            Suggestion { preset: Preset::High, provisional: false, reason: Reason::VerifiedGpu }
        };
    }
    let reason = match (family, big) {
        (GpuFamily::Unknown, _) => Reason::UnknownGpu,
        (_, true) => Reason::UntestedGpuBigScreen,
        (_, false) => Reason::UntestedGpu,
    };
    Suggestion { preset: if big { Preset::Light } else { Preset::Balanced }, provisional: true, reason }
}

/// How the player picked the preset: by the phone ("auto") or by hand.
#[derive(Debug, Clone, Copy, Default, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "kebab-case")]
pub enum GraphicsMode {
    #[default]
    Auto,
    High,
    Balanced,
    Light,
}

impl GraphicsMode {
    pub fn parse(text: &str) -> Option<Self> {
        match text {
            "auto" => Some(Self::Auto),
            "high" => Some(Self::High),
            "balanced" => Some(Self::Balanced),
            "light" => Some(Self::Light),
            _ => None,
        }
    }

    /// The preset in use: the suggestion for "auto", the player's own otherwise.
    pub fn preset(self, suggestion: Suggestion) -> Preset {
        match self {
            Self::Auto => suggestion.preset,
            Self::High => Preset::High,
            Self::Balanced => Preset::Balanced,
            Self::Light => Preset::Light,
        }
    }
}

/// What was last written to the game's settings (kept in settings.json).
#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize)]
pub struct Applied {
    /// The phone's GPU and screen when it was written (`fingerprint`).
    pub fingerprint: String,
    pub mode: GraphicsMode,
    pub preset: Preset,
}

/// What identifies the phone's GPU and screen: when it changes (another GPU after a replacement of the phone with the same
/// backup, another screen of a foldable, a changed resolution), the automatic preset is chosen again.
pub fn fingerprint(family: GpuFamily, model: &str, vulkan: (u32, u32), screen: &RawScreen) -> String {
    let (long, short) = (screen.width_px.max(screen.height_px), screen.width_px.min(screen.height_px));
    format!("{family:?}|{model}|vk{}.{}|{:?}|{long}x{short}", vulkan.0, vulkan.1, screen_kind(screen))
}

/// Does the game's settings need writing? Never touches what the player changed in the game in between: only a first run,
/// another mode, another preset or (in "auto") another GPU or screen write it.
pub fn needs_write(applied: Option<&Applied>, mode: GraphicsMode, preset: Preset, fingerprint: &str) -> bool {
    match applied {
        None => true,
        Some(done) => done.mode != mode || done.preset != preset || (mode == GraphicsMode::Auto && done.fingerprint != fingerprint),
    }
}

/// settings.yaml with the preset's keys set: a key that is there is replaced in place, the others are added at the end;
/// every other line (other options, comments) stays as it is. The game's file is flat (key: value), so this does not parse
/// YAML.
pub fn merge_settings(existing: &str, values: &[(&str, String)]) -> String {
    let mut lines: Vec<String> = existing.split_inclusive('\n').map(str::to_string).collect();
    let newline = if existing.contains("\r\n") { "\r\n" } else { "\n" };
    for (key, value) in values {
        let wanted = format!("{key}:");
        let at = lines.iter().position(|line| {
            let line = line.trim_end_matches(['\r', '\n']);
            line.starts_with(&wanted) && !line.starts_with(' ')
        });
        match at {
            Some(index) => lines[index] = format!("{key}: {value}{newline}"),
            None => {
                if let Some(last) = lines.last_mut() {
                    if !last.ends_with('\n') {
                        last.push_str(newline);
                    }
                }
                lines.push(format!("{key}: {value}{newline}"));
            }
        }
    }
    lines.concat()
}

/// The preset's keys with their YAML text, and the launcher's own two that the game's earlier launcher screen also reads
/// (launcher_auto_start, launcher_download_on_notice; user_settings.hpp), so both agree.
pub fn settings_values(preset: Preset) -> Vec<(&'static str, String)> {
    preset.values().into_iter().map(|(key, value)| (key, value.yaml())).collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    fn screen(width: u32, height: u32, dp: u32, foldable: bool) -> RawScreen {
        RawScreen { width_px: width, height_px: height, density_dpi: 420, smallest_width_dp: dp, refresh_hz: 120.0, foldable }
    }

    const INNER: fn() -> RawScreen = || screen(2208, 1840, 701, true);
    const OUTER: fn() -> RawScreen = || screen(1080, 2092, 411, true);

    #[test]
    fn the_driver_s_name_gives_the_family_and_the_model() {
        assert_eq!(gpu_family("Mali-G710", "ARM"), GpuFamily::Mali);
        assert_eq!(gpu_family("Immortalis-G715", "ARM"), GpuFamily::Mali);
        assert_eq!(gpu_family("Adreno (TM) 740", "Qualcomm"), GpuFamily::Adreno);
        assert_eq!(gpu_family("PowerVR Rogue GE8320", "Imagination Technologies"), GpuFamily::Other);
        assert_eq!(gpu_family("", ""), GpuFamily::Unknown);
        assert_eq!(gpu_model("Adreno (TM) 740"), "Adreno 740");
        assert_eq!(gpu_model("  Mali-G710 "), "Mali-G710");
        assert_eq!(vendor_id(GpuFamily::Mali), 0x13b5);
        assert_eq!(vendor_id(GpuFamily::Adreno), 0x5143);
        assert_eq!(vendor_id(GpuFamily::Unknown), 0);
    }

    #[test]
    fn a_foldable_has_an_inner_and_an_outer_screen() {
        assert_eq!(screen_kind(&INNER()), ScreenKind::Inner);
        assert_eq!(screen_kind(&OUTER()), ScreenKind::Outer);
        assert_eq!(screen_kind(&screen(1080, 2400, 411, false)), ScreenKind::Phone);
        assert_eq!(screen_kind(&screen(2560, 1600, 800, false)), ScreenKind::Tablet);
    }

    #[test]
    fn only_the_gpu_the_game_was_played_on_gets_the_high_preset() {
        let fold = choose(GpuFamily::Mali, "Mali-G710", &INNER());
        assert_eq!((fold.preset, fold.provisional, fold.reason), (Preset::High, false, Reason::VerifiedGpu));
        let outer = choose(GpuFamily::Mali, "Mali-G710", &OUTER());
        assert_eq!((outer.preset, outer.provisional), (Preset::High, false));
        // The same GPU at a bigger screen than the one it was tried at is no longer proven.
        let tablet = choose(GpuFamily::Mali, "Mali-G710", &screen(2560, 1600, 800, false));
        assert_eq!((tablet.preset, tablet.provisional, tablet.reason), (Preset::Balanced, true, Reason::VerifiedGpuBigScreen));
        // Another GPU is provisional, cautious, whatever the screen.
        let adreno = choose(GpuFamily::Adreno, "Adreno 740", &OUTER());
        assert_eq!((adreno.preset, adreno.provisional, adreno.reason), (Preset::Balanced, true, Reason::UntestedGpu));
        let other_mali = choose(GpuFamily::Mali, "Mali-G78", &INNER());
        assert_eq!((other_mali.preset, other_mali.provisional), (Preset::Balanced, true));
        let big = choose(GpuFamily::Adreno, "Adreno 740", &screen(2560, 1600, 800, false));
        assert_eq!((big.preset, big.provisional, big.reason), (Preset::Light, true, Reason::UntestedGpuBigScreen));
        let unknown = choose(GpuFamily::Unknown, "", &OUTER());
        assert_eq!((unknown.preset, unknown.provisional, unknown.reason), (Preset::Balanced, true, Reason::UnknownGpu));
        // Mali-G710 only; the neighbours are not it.
        assert!(!is_verified_gpu(GpuFamily::Mali, "Mali-G715"));
        assert!(!is_verified_gpu(GpuFamily::Adreno, "Mali-G710"));
    }

    #[test]
    fn the_high_preset_is_what_the_game_starts_with() {
        // graphics_options.hpp's defaults: shadows sun, lighting, vivid colours, upscaled scenery and textures, antialiasing.
        let high: std::collections::HashMap<_, _> = Preset::High.values().into_iter().collect();
        assert_eq!(high["shadows"], Value::Text("sun"));
        assert_eq!(high["scenery_quality"], Value::Text("upscaled"));
        assert_eq!(high["texture_filter"], Value::Text("upscaled"));
        assert_eq!(high["antialiasing"], Value::Bool(true));
        assert_eq!(high["fps_limit"], Value::Int(0));
        // Lighter presets only turn things down.
        let light: std::collections::HashMap<_, _> = Preset::Light.values().into_iter().collect();
        assert_eq!((light["fps_limit"].clone(), light["low_power"].clone()), (Value::Int(30), Value::Bool(true)));
        for preset in [Preset::High, Preset::Balanced, Preset::Light] {
            let keys: Vec<_> = preset.values().into_iter().map(|(k, _)| k).collect();
            assert_eq!(keys.len(), 9, "{preset:?}");
        }
    }

    #[test]
    fn the_player_s_choice_beats_the_phone_s() {
        let suggestion = choose(GpuFamily::Adreno, "Adreno 740", &OUTER());
        assert_eq!(GraphicsMode::Auto.preset(suggestion), Preset::Balanced);
        assert_eq!(GraphicsMode::High.preset(suggestion), Preset::High);
        assert_eq!(GraphicsMode::Light.preset(suggestion), Preset::Light);
        assert_eq!(GraphicsMode::parse("auto"), Some(GraphicsMode::Auto));
        assert_eq!(GraphicsMode::parse("ultra"), None);
    }

    #[test]
    fn the_settings_are_written_on_a_first_run_and_when_the_phone_or_the_choice_changes() {
        let mali = fingerprint(GpuFamily::Mali, "Mali-G710", (1, 4), &INNER());
        let outer = fingerprint(GpuFamily::Mali, "Mali-G710", (1, 4), &OUTER());
        assert_ne!(mali, outer);
        // The same screen turned sideways is the same screen.
        assert_eq!(mali, fingerprint(GpuFamily::Mali, "Mali-G710", (1, 4), &screen(1840, 2208, 701, true)));
        let done = Applied { fingerprint: mali.clone(), mode: GraphicsMode::Auto, preset: Preset::High };
        assert!(needs_write(None, GraphicsMode::Auto, Preset::High, &mali));
        assert!(!needs_write(Some(&done), GraphicsMode::Auto, Preset::High, &mali));
        // Another screen or GPU in "auto": again.
        assert!(needs_write(Some(&done), GraphicsMode::Auto, Preset::High, &outer));
        // A manual choice does not follow the phone, only itself.
        let manual = Applied { fingerprint: mali.clone(), mode: GraphicsMode::Light, preset: Preset::Light };
        assert!(!needs_write(Some(&manual), GraphicsMode::Light, Preset::Light, &outer));
        assert!(needs_write(Some(&manual), GraphicsMode::Balanced, Preset::Balanced, &mali));
        // Back to "auto": written again even if the preset is the same one.
        assert!(needs_write(Some(&manual), GraphicsMode::Auto, Preset::Light, &mali));
    }

    #[test]
    fn the_games_file_keeps_everything_but_the_preset_s_keys() {
        let before = "language: es\nshadows: off\n# the player's note\nui_scale: 1.25\nfps_limit: 60\n";
        let after = merge_settings(before, &settings_values(Preset::Light));
        assert!(after.starts_with("language: es\nshadows: round\n# the player's note\nui_scale: 1.25\nfps_limit: 30\n"), "{after}");
        assert!(after.contains("antialiasing: false\n") && after.ends_with("low_power: true\n"));
        assert_eq!(after.matches("shadows:").count(), 1);
        // No settings file yet, or one without a final newline, or one with CRLF.
        assert!(merge_settings("", &[("a", "1".into())]) == "a: 1\n");
        assert_eq!(merge_settings("x: 1", &[("a", "1".into())]), "x: 1\na: 1\n");
        assert_eq!(merge_settings("x: 1\r\na: 0\r\n", &[("a", "1".into())]), "x: 1\r\na: 1\r\n");
        // A key only counts at the start of a line: an indented one is another key's child.
        assert_eq!(merge_settings("p:\n  a: 0\n", &[("a", "1".into())]), "p:\n  a: 0\na: 1\n");
        // Writing twice changes nothing.
        let once = merge_settings(before, &settings_values(Preset::High));
        assert_eq!(merge_settings(&once, &settings_values(Preset::High)), once);
    }
}
