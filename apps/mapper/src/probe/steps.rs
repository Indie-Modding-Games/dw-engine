//! The test's steps, moved on each frame as the link answers.

use super::*;

/// Each frame: moves the test on when the link has answered (or gives up when it does not).
pub fn tick(app: &mut MapperApp) {
    if !app.probe.is_running() {
        return;
    }
    if !app.live.is_connected() {
        app.probe.stage = Stage::Idle;
        return;
    }
    let now = Instant::now();
    let stage = std::mem::take(&mut app.probe.stage);
    app.probe.stage = match stage {
        Stage::ReadingBefore { plan, reads, since } => reading_before(app, plan, reads, since, now),
        Stage::Reloading {
            before,
            plan,
            reloads,
            failures,
            since,
        } => reloading(app, before, plan, (reloads, failures), since, now),
        Stage::Pressing { before, at } if ready(app, at, now) => {
            app.live.send(Command::Press {
                keys: vec![PRESS_KEY.to_owned()],
                ticks: PRESS_TICKS,
            });
            Stage::Running {
                before,
                until: now + RUN_FOR,
            }
        }
        Stage::Starting { run, at } if ready(app, at, now) => {
            app.live.send(Command::StoryRun(run));
            Stage::Idle
        }
        Stage::Running { before, until } if now >= until => {
            app.live.send(Command::ReadStory);
            Stage::ReadingAfter {
                before,
                reads: app.live.story_reads,
                since: now,
            }
        }
        Stage::ReadingAfter {
            before,
            reads,
            since,
        } => reading_after(app, before, reads, since, now),
        other => other,
    };
}

/// Whether a press or a start goes now: from `at`, once no script runs or it waited enough.
fn ready(app: &MapperApp, at: Instant, now: Instant) -> bool {
    now >= at && (now >= at + BUSY_WAIT || !app.live.view.as_ref().is_some_and(|v| v.busy))
}

fn reading_before(
    app: &mut MapperApp,
    plan: TestPlan,
    reads: u64,
    since: Instant,
    now: Instant,
) -> Stage {
    if app.live.story_reads > reads {
        let before = snapshot(app);
        let (reloads, failures) = (app.live.reloads, app.live.failures);
        write_place_and_reload(app, &plan);
        Stage::Reloading {
            before,
            plan,
            reloads,
            failures,
            since: now,
        }
    } else if now - since > READ_WAIT {
        Stage::Idle
    } else {
        Stage::ReadingBefore { plan, reads, since }
    }
}

/// Waits for the map to load again, then presses, starts the section or lets the event run.
fn reloading(
    app: &mut MapperApp,
    before: Snapshot,
    plan: TestPlan,
    (reloads, failures): (u64, u64),
    since: Instant,
    now: Instant,
) -> Stage {
    if app.live.failures > failures {
        // The game refused a write or the reload: its error is in the messages.
        return Stage::Idle;
    }
    if app.live.reloads > reloads {
        return if let Some(run) = app.probe.run.take() {
            Stage::Starting {
                run,
                at: now + PRESS_AFTER,
            }
        } else if plan.press {
            Stage::Pressing {
                before,
                at: now + PRESS_AFTER,
            }
        } else {
            Stage::Running {
                before,
                until: now + RUN_FOR,
            }
        };
    }
    if now - since > RELOAD_WAIT {
        app.mapper
            .messages
            .push(Message::Error(text::test_no_reload().to_owned()));
        return Stage::Idle;
    }
    Stage::Reloading {
        before,
        plan,
        reloads,
        failures,
        since,
    }
}

fn reading_after(
    app: &mut MapperApp,
    before: Snapshot,
    reads: u64,
    since: Instant,
    now: Instant,
) -> Stage {
    if app.live.story_reads > reads {
        let mut diff = StoryDiff::between(&before, &snapshot(app));
        diff.event = app.probe.event.clone();
        app.probe.diff = Some(diff);
        Stage::Idle
    } else if now - since > READ_WAIT {
        Stage::Idle
    } else {
        Stage::ReadingAfter {
            before,
            reads,
            since,
        }
    }
}

/// Writes the story, puts the player at the event and reloads the map, which reads the saved
/// story and texts again and enters where the player stands (a place after the reload would be
/// undone by the map's entry).
fn write_place_and_reload(app: &MapperApp, plan: &TestPlan) {
    let live = &app.live;
    for write in plan.writes.iter().filter_map(|&need| story_write(need)) {
        live.send(Command::StorySet(write));
    }
    if let Some(place) = &plan.place {
        live.send(Command::Place(place.clone()));
    }
    live.reload();
    if live.view.as_ref().is_some_and(|view| view.paused) {
        live.send(Command::Resume);
    }
}
