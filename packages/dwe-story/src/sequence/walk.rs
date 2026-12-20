//! The walk through a section: its blocks, the arms of its `if`s and where everyone is.

use super::*;

impl Walker<'_, '_> {
    /// Runs a block; `at` is the path of its first statement's block (`calls`: the statement
    /// all of it shows under, inside a routine). False when the section ended.
    pub(super) fn block(
        &mut self,
        block: &Block,
        parent: &StmtPath,
        calls: Option<&StmtPath>,
    ) -> bool {
        for (index, stmt) in block.iter().enumerate() {
            let mut path = parent.clone();
            path.index = index;
            if !self.stmt(stmt, &path, calls) {
                return false;
            }
        }
        true
    }

    pub(super) fn stmt(&mut self, stmt: &Stmt, path: &StmtPath, calls: Option<&StmtPath>) -> bool {
        let shown = calls.unwrap_or(path);
        match &stmt.kind {
            StmtKind::Call(call) => self.call(call, stmt.line, shown),
            StmtKind::Local { value, .. } | StmtKind::Assign { value, .. } => {
                // `local choice = story.set_selection(...)`.
                if value.story_call_name().is_some() {
                    self.call(value, stmt.line, shown)
                } else {
                    true
                }
            }
            StmtKind::Return(values) => {
                if let Some(call) = values.first()
                    && (call.story_call_name().is_some() || call.routine_call_name().is_some())
                {
                    self.call(call, stmt.line, shown);
                }
                false
            }
            StmtKind::If { arms, otherwise } => {
                let blocks = children(stmt);
                let chosen = self.arm(path, &blocks, otherwise.is_none(), arms.len());
                match chosen.and_then(|arm| blocks.get(arm).map(|block| (arm, *block))) {
                    Some((arm, block)) => self.block(block, &path.child(arm, 0), calls),
                    None => true,
                }
            }
            StmtKind::While { body, .. } | StmtKind::Do(body) => {
                self.block(body, &path.child(0, 0), calls)
            }
            StmtKind::Function { .. } | StmtKind::Break | StmtKind::Comment(_) => true,
        }
    }

    /// The arm of an `if` the timeline follows (None: the missing `else`).
    pub(super) fn arm(
        &self,
        path: &StmtPath,
        blocks: &[&Block],
        no_else: bool,
        arms: usize,
    ) -> Option<usize> {
        if let Some(follow) = self.follow
            && self.routine.is_none()
            && let Some(&(index, arm)) = follow.blocks.get(path.blocks.len())
            && follow.blocks.starts_with(&path.blocks)
            && index == path.index
        {
            return Some(arm);
        }
        let count = |block: &Block| {
            let mut calls = 0;
            walk_exprs(block, &mut |expr| {
                calls += usize::from(expr.story_call_name().is_some());
            });
            calls
        };
        let mut best = no_else.then_some((0, arms));
        for (arm, block) in blocks.iter().enumerate() {
            let calls = count(block);
            if best.is_none_or(|(most, _)| calls > most || (calls == most && arm >= arms)) {
                best = Some((calls, arm));
            }
        }
        best.map(|(_, arm)| arm).filter(|&arm| arm < blocks.len())
    }
    pub(super) fn push(&mut self, cue: Cue) {
        self.sequence.cues.push(cue);
    }

    pub(super) fn position(&self, track: Track) -> Option<Vec3> {
        self.poses.get(&track).map(|pose| pose.position)
    }

    /// The walk (animation 0) or run speed of a character, a frame.
    pub(super) fn speed(&self, who: i64, animation: i64) -> f32 {
        let pair = match who {
            PLAYER => self.speeds.player,
            PARTNER => self.speeds.partner,
            _ => self.speeds.other,
        };
        pair[usize::from(animation != 0)]
    }

    /// The speed a walk goes at: the walk or run speed of who walks.
    pub(super) fn walk_speed(&self, who: Option<i64>, animation: Option<i64>) -> Option<f32> {
        who.map(|who| self.speed(who, animation.unwrap_or(0)))
    }

    /// The yaw `who` faces `target` with.
    pub(super) fn facing(&self, who: i64, target: i64) -> Option<f32> {
        let from = self.position(Track::Actor(who))?;
        let to = self.position(Track::Actor(target))?;
        let direction = to - from;
        (direction.length_squared() > 1.0).then(|| direction.x.atan2(direction.z))
    }

    /// Where a walk to a character stops: a touch short of it.
    pub(super) fn near(&self, who: i64, target: i64) -> Option<Vec3> {
        let from = self.position(Track::Actor(who))?;
        let to = self.position(Track::Actor(target))?;
        let gap = to - from;
        let length = gap.length();
        Some(if length <= TOUCH_DISTANCE {
            from
        } else {
            from + gap * ((length - TOUCH_DISTANCE) / length)
        })
    }
}
