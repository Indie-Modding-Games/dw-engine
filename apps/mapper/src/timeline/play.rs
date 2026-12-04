//! Playing the open section in a connected game and following the statement it runs.

use super::*;

/// The characters the game has on the map shown, by the model's ids, and how far each is from
/// where the model has it at the playhead (with both points, for the canvas).
pub(super) fn drift(
    mapper: &Mapper,
    view: Option<&LiveView>,
    sequence: &Sequence,
) -> Vec<(Track, f32, Vec3, Vec3)> {
    let Some(view) = view else {
        return Vec::new();
    };
    let frame = mapper.timeline.playhead;
    sequence
        .tracks()
        .into_iter()
        .filter_map(|track| {
            let Track::Actor(id) = track else { return None };
            let live = match id {
                PLAYER => view.player,
                PARTNER => view.partner,
                id => view
                    .npcs
                    .iter()
                    .find(|npc| npc.id.is_some_and(|known| i64::from(known) == id))
                    .copied(),
            }?;
            let game = Vec3::new(live.x, live.y, live.z);
            let model = sequence.pose_at(track, frame)?.position;
            let ground = Vec2::new(game.x - model.x, game.z - model.z).length();
            Some((track, ground, game, model))
        })
        .collect()
}

/// Starts playing the open section in the game: from its start, or from the statement chosen
/// (the playhead's when none is) with the code that places everyone first.
pub(super) fn start_play(app: &mut MapperApp, sequence: &Sequence, from_here: bool) {
    let Some(open) = app.mapper.section.clone() else {
        return;
    };
    let mut run = StoryRun {
        script: open.script,
        section: open.section,
        code: None,
    };
    let mut sent = None;
    if from_here {
        let at = open.selected.clone().or_else(|| {
            sequence
                .path_at(app.mapper.timeline.playhead as u32)
                .cloned()
        });
        let Some(at) = at else {
            app.mapper
                .messages
                .push(Message::Error(text::play_needs_cue().to_owned()));
            return;
        };
        match app.mapper.play_from_here(&at) {
            Ok(section) => {
                run.code = Some(section.code.clone());
                sent = Some(section);
            }
            Err(message) => {
                app.mapper.messages.push(Message::Error(message));
                return;
            }
        }
    }
    let state = &mut app.timeline_ui;
    state.played = Some((open.script, open.section));
    state.sent = sent;
    state.follow = true;
    state.game_at = None;
    crate::probe::ask_play(app, run);
}

/// Each frame: reads the story while following the game, finds the statement it runs and moves
/// the playhead there, and puts the playhead at the statement the section editor chose.
pub fn tick(app: &mut MapperApp) {
    let selected = app
        .mapper
        .section
        .as_ref()
        .and_then(|open| open.selected.clone());
    if !app.mapper.timeline.shown {
        app.timeline_ui.last_selected = selected;
        return;
    }
    let now = Instant::now();
    let connected = app.live.is_connected();
    let state = &mut app.timeline_ui;
    if state.follow && connected && state.next_read.is_none_or(|at| now >= at) {
        app.live.send(Command::ReadStory);
        state.next_read = Some(now + READ_EVERY);
    }
    let Some(sequence) = app.mapper.sequence() else {
        return;
    };
    state.game_at = connected
        .then(|| game_statement(&app.mapper, app.live.story.as_ref(), state, &sequence))
        .flatten();
    if state.follow
        && let Some(cue) = state.game_at.as_ref().and_then(|at| sequence.cue_of(at))
    {
        app.mapper.timeline.playhead = cue.start as f32;
    } else if selected != state.last_selected
        && let Some(cue) = selected.as_ref().and_then(|at| sequence.cue_of(at))
    {
        app.mapper.timeline.playhead = cue.start as f32;
    }
    app.timeline_ui.last_selected = selected;
}

/// The statement of the open section the game runs now, from the lines `story_state` gives: the
/// lines of the code sent for it, or of the section's own file.
fn game_statement(
    mapper: &Mapper,
    story: Option<&mapper_live::StoryState>,
    state: &TimelineUi,
    sequence: &Sequence,
) -> Option<StmtPath> {
    let open = mapper.section.as_ref()?;
    let running = story?.sections.iter().find(|running| {
        running.script == u32::from(open.script) && running.section == u32::from(open.section)
    })?;
    if let Some(sent) = state
        .sent
        .as_ref()
        .filter(|sent| sent.script == open.script && sent.section == open.section)
    {
        return running.lines.iter().find_map(|&line| {
            let line = usize::try_from(line).ok()?;
            sent.lines.get(&line).cloned()
        });
    }
    sequence
        .cue_at_lines(&running.lines)
        .map(|cue| cue.path.clone())
}
