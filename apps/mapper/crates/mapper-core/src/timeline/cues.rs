//! Editing the timeline's commands: choosing one, moving its points and frames, and adding new ones.

use super::*;

impl Mapper {
    /// Selects a statement from the timeline and puts the playhead at its start.
    pub(crate) fn select_cue(&mut self, path: StmtPath) {
        let start = self
            .sequence()
            .and_then(|sequence| sequence.cue_of(&path).map(|cue| cue.start));
        if let Some(open) = &mut self.section {
            open.selected = Some(path);
        }
        if let Some(start) = start {
            self.timeline.playhead = start as f32;
        }
    }

    /// The statement at a path of the code shown, as a story call to change.
    fn call_at(&self, path: &StmtPath) -> Option<Stmt> {
        let stmt = edit::stmt_at(self.open_code()?, path)?.clone();
        let mut probe = stmt.clone();
        edit::call_of_mut(&mut probe)?;
        Some(stmt)
    }

    /// Changes a call's operands (one undo step, or part of the drag's).
    fn edit_operands(&mut self, path: &StmtPath, change: impl FnOnce(&str, &mut Vec<Expr>)) {
        let Some(mut stmt) = self.call_at(path) else {
            return;
        };
        let before = stmt.clone();
        if let Some((name, arguments)) = edit::call_of_mut(&mut stmt) {
            let name = name.to_owned();
            change(&name, arguments);
        }
        if stmt != before {
            self.edit_story(StoryEdit::Replace {
                at: path.clone(),
                stmt,
            });
        }
    }

    /// Moves where a walk, a slide or a pan goes to the ground under a canvas point.
    pub(crate) fn set_cue_point(&mut self, path: &StmtPath, at: Vec2) {
        let Some(ground) = self.ground_at(at) else {
            return;
        };
        let (x, z) = sequence::original_point(ground);
        self.edit_operands(path, |name, arguments| {
            if let Some((ox, oz)) = point_operands(name)
                && oz < arguments.len()
            {
                arguments[ox] = Expr::Number(x);
                arguments[oz] = Expr::Number(z);
            }
        });
    }

    /// Sets the frames of a wait or a timed move.
    pub(crate) fn set_cue_frames(&mut self, path: &StmtPath, frames: u32) {
        let frames = i64::from(frames.max(1));
        self.edit_operands(path, |name, arguments| {
            if let Some(index) = frames_operand(name)
                && index < arguments.len()
            {
                arguments[index] = Expr::Number(frames);
            }
        });
    }

    /// Swaps a statement with its neighbour, keeping the section's end last.
    pub(crate) fn move_cue(&mut self, path: &StmtPath, later: bool) {
        let Some(code) = self.open_code() else { return };
        let Some(block) = edit::block_of(code, path) else {
            return;
        };
        let other = if later {
            path.index + 1
        } else {
            match path.index.checked_sub(1) {
                Some(index) => index,
                None => return,
            }
        };
        let ends = |index: usize| {
            block
                .get(index)
                .is_none_or(|stmt| matches!(stmt.kind, StmtKind::Return(_)))
        };
        if ends(path.index) || ends(other) {
            self.messages
                .push(Message::Error(text::cue_keeps_end().to_owned()));
            return;
        }
        self.edit_story(StoryEdit::Move {
            at: path.clone(),
            later,
        });
    }

    /// Adds a command at the playhead: after the statement running then (at the top when none
    /// runs yet), for the character of the chosen statement (the player when it has none), to
    /// the ground under a canvas point when one is given.
    pub(crate) fn add_cue(&mut self, kind: NewCue, at: Option<Vec2>) {
        let Some(sequence) = self.sequence() else {
            return;
        };
        let Some(open) = self.section.clone() else {
            return;
        };
        let frame = self.timeline.playhead;
        let insert_at = self.cue_insert_point(&sequence, frame);
        let who = open
            .selected
            .as_ref()
            .and_then(|path| sequence.cue_of(path))
            .and_then(|cue| match cue.track {
                Track::Actor(id) => Some(id),
                _ => None,
            })
            .unwrap_or(PLAYER);
        let pose = sequence.pose_at(Track::Actor(who), frame);
        let target = CueTarget {
            who,
            pose,
            point: at
                .and_then(|at| self.ground_at(at))
                .or_else(|| pose.map(|pose| pose.position))
                .unwrap_or(Vec3::ZERO),
            camera: at
                .and_then(|at| self.ground_at(at))
                .or_else(|| sequence.pose_at(Track::Camera, frame).map(|p| p.position))
                .unwrap_or(Vec3::ZERO),
        };
        let (call, new_line) = match kind {
            NewCue::Text => {
                let key = self.free_text_key(open.script);
                let call = Expr::story_call("show_textbox", vec![Expr::Str(key.clone())]);
                (call, Some(key))
            }
            _ => (new_cue_call(kind, &target), None),
        };
        self.insert_cue(insert_at, call, new_line);
    }

    /// Where a new command goes: after the statement running at `frame`, or at the top.
    fn cue_insert_point(&self, sequence: &Sequence, frame: f32) -> StmtPath {
        let after = sequence
            .cues
            .iter()
            .filter(|cue| cue.routine.is_none())
            .rfind(|cue| cue.start as f32 <= frame)
            .map(|cue| cue.path.clone());
        let Some(mut path) = after else {
            return StmtPath::top(0);
        };
        let ends = self
            .open_code()
            .and_then(|code| edit::stmt_at(code, &path))
            .is_some_and(|stmt| matches!(stmt.kind, StmtKind::Return(_)));
        if !ends {
            path.index += 1;
        }
        path
    }

    /// Inserts the call (with its command's hint) as one undo step, with its new line if any.
    fn insert_cue(&mut self, at: StmtPath, call: Expr, new_line: Option<String>) {
        let hint = call
            .story_call_name()
            .and_then(|(name, _)| dwe_story::commands::command(name))
            .and_then(|command| command.hint());
        let stmt = Stmt {
            comment: hint,
            ..Stmt::new(StmtKind::Call(call))
        };
        if let Some(map) = &mut self.map {
            map.history.begin_group();
        }
        self.edit_story(StoryEdit::Insert {
            at: at.clone(),
            stmt,
        });
        if let Some(key) = new_line {
            self.set_text(&key, text::cue_new_line());
        }
        if let Some(map) = &mut self.map {
            map.history.end_group();
        }
        self.select_cue(at);
    }

    /// The ground under a canvas point, in world space.
    fn ground_at(&self, at: Vec2) -> Option<Vec3> {
        let map = self.map.as_ref()?;
        map.camera
            .ground_at_background(self.view.to_background(at), 0.0)
    }
}

/// `story.PLAYER`, `story.PARTNER` or an NPC's script id.
fn entity_expr(id: i64) -> Expr {
    match id {
        PLAYER => Expr::name("PLAYER"),
        PARTNER => Expr::name("PARTNER"),
        id => Expr::Number(id),
    }
}
/// Who a new command is for and where it points.
struct CueTarget {
    who: i64,
    pose: Option<Pose>,
    /// The ground point given, else where the character stands.
    point: Vec3,
    /// The ground point given, else where the camera is.
    camera: Vec3,
}

/// The call of a new command other than a line of text.
fn new_cue_call(kind: NewCue, target: &CueTarget) -> Expr {
    let (x, z) = sequence::original_point(target.point);
    let entity = entity_expr(target.who);
    let number = Expr::Number;
    match kind {
        NewCue::Walk => Expr::story_call(
            "entity_walk_to",
            vec![entity, number(x), number(z), number(0), number(0)],
        ),
        NewCue::Turn => {
            let facing = target.pose.map_or(0.0, |pose| {
                let direction = target.point - pose.position;
                direction.x.atan2(direction.z)
            });
            Expr::story_call(
                "entity_set_rotation",
                vec![entity, number(sequence::rotation_of(facing))],
            )
        }
        NewCue::Delay => Expr::story_call("delay", vec![number(NEW_FRAMES)]),
        NewCue::CameraTo => {
            let (cx, cz) = sequence::original_point(target.camera);
            Expr::story_call(
                "move_camera_to",
                vec![number(NEW_FRAMES), number(cx), number(cz)],
            )
        }
        NewCue::CameraToEntity => {
            Expr::story_call("move_camera_to_entity", vec![entity, number(NEW_FRAMES)])
        }
        NewCue::Animation => Expr::story_call("play_animation", vec![entity, number(0)]),
        NewCue::Text => unreachable!("a line of text is added with its key"),
    }
}
