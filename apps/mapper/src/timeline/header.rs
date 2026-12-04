//! The buttons over the rows: the playhead, zoom, play and step, reorder and add.

use super::*;

pub(super) fn header(
    app: &mut MapperApp,
    ui: &mut egui::Ui,
    sequence: &Sequence,
    actions: &mut Vec<Action>,
    play: &mut Option<bool>,
) {
    ui.horizontal_wrapped(|ui| transport(app, ui, sequence, play));
    ui.horizontal_wrapped(|ui| cue_tools(app, ui, sequence, actions));
}

/// The playhead, the zoom, playing and stepping the game, and where the game is.
fn transport(app: &mut MapperApp, ui: &mut egui::Ui, sequence: &Sequence, play: &mut Option<bool>) {
    let connected = app.live.is_connected();
    let paused = app.live.view.as_ref().is_some_and(|view| view.paused);
    let state = &mut app.timeline_ui;
    ui.strong(text::timeline());
    let playhead = app.mapper.timeline.playhead;
    ui.monospace(format!(
        "{:.0} / {}",
        playhead,
        text::frames(sequence.length)
    ));
    ui.separator();
    ui.label(text::timeline_zoom());
    ui.add(
        egui::Slider::new(&mut state.zoom, 1.0..=40.0)
            .logarithmic(true)
            .show_value(false),
    );
    ui.separator();
    play_buttons(ui, &app.live, connected, paused, play);
    ui.add_enabled(
        connected,
        egui::Checkbox::new(&mut state.follow, text::timeline_follow()),
    )
    .on_hover_text(text::timeline_follow_hint());
    if connected && state.played.is_some() {
        match &state.game_at {
            Some(at) => ui.weak(format!("{} {}", text::timeline_game_at(), path_text(at))),
            None => ui.weak(text::timeline_game_idle()),
        };
    }
}

fn play_buttons(
    ui: &mut egui::Ui,
    live: &LivePanel,
    connected: bool,
    paused: bool,
    play: &mut Option<bool>,
) {
    if ui
        .add_enabled(connected, egui::Button::new(text::play()))
        .on_hover_text(text::play_hint())
        .on_disabled_hover_text(text::play_offline())
        .clicked()
    {
        *play = Some(false);
    }
    if ui
        .add_enabled(connected, egui::Button::new(text::play_from_here()))
        .on_hover_text(text::play_from_here_hint())
        .on_disabled_hover_text(text::play_offline())
        .clicked()
    {
        *play = Some(true);
    }
    if paused {
        if ui
            .add_enabled(connected, egui::Button::new(text::live_resume()))
            .clicked()
        {
            live.send(Command::Resume);
        }
    } else if ui
        .add_enabled(connected, egui::Button::new(text::live_pause()))
        .clicked()
    {
        live.send(Command::Pause);
    }
    if ui
        .add_enabled(
            connected && paused,
            egui::Button::new(text::timeline_frame()),
        )
        .on_hover_text(text::timeline_frame_hint())
        .clicked()
    {
        live.send(Command::Advance(TICKS_PER_FRAME));
        live.send(Command::ReadStory);
    }
    if ui
        .add_enabled(
            connected && paused,
            egui::Button::new(text::live_step_second()),
        )
        .clicked()
    {
        live.send(Command::Advance(60));
        live.send(Command::ReadStory);
    }
}

/// Moving the chosen block, adding one, and how far the game's characters drift.
fn cue_tools(app: &MapperApp, ui: &mut egui::Ui, sequence: &Sequence, actions: &mut Vec<Action>) {
    let selected = app
        .mapper
        .section
        .as_ref()
        .and_then(|open| open.selected.clone());
    if let Some(path) = &selected {
        ui.monospace(path_text(path));
        for (label, later) in [(text::cue_earlier(), false), (text::cue_later(), true)] {
            if ui
                .button(label)
                .on_hover_text(text::cue_move_hint())
                .clicked()
            {
                actions.push(Action::MoveCue {
                    path: path.clone(),
                    later,
                });
            }
        }
        ui.separator();
    }
    ui.label(text::timeline_add())
        .on_hover_text(text::timeline_add_hint());
    for kind in NewCue::ALL {
        if ui.small_button(kind.label()).clicked() {
            actions.push(Action::AddCue { kind, at: None });
        }
    }
    let drift = drift(&app.mapper, app.live.shows(&app.mapper), sequence);
    if !drift.is_empty() {
        ui.separator();
        let words: Vec<String> = drift
            .iter()
            .map(|(track, units, ..)| text::drift(&text::track_name(*track), *units))
            .collect();
        ui.label(format!("{}: {}", text::drift_label(), words.join(" · ")))
            .on_hover_text(text::drift_hint());
    }
}
