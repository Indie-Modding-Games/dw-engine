//! Story patches: a new one, its checks and taking a module's section into it.

use super::*;

impl StoryFile {
    /// An empty patch of a script, with a header comment.
    pub fn new_patch(script: u16, header: &str) -> Self {
        let mut preamble = vec![Stmt::new(StmtKind::Comment(header.to_owned()))];
        for (name, value) in STORY_LOCALS {
            let value = match value.split_once('.') {
                Some((object, field)) => Expr::field(Expr::name(object), field),
                None => Expr::name(value),
            };
            preamble.push(Stmt::new(StmtKind::Local {
                name: name.to_owned(),
                attrib: Some("const".to_owned()),
                value,
            }));
        }
        Self {
            preamble,
            has_routines: false,
            routines: Vec::new(),
            script,
            sections: Vec::new(),
            rewrites: Vec::new(),
        }
    }
    /// Checks what the game and `dwx` need of a patch: every `routines.<name>` it uses is one of
    /// its own routines (the module's are out of its reach), `original` only as `original()`.
    pub fn check_patch(&self) -> Result<()> {
        let own: BTreeSet<&str> = self.routines.iter().map(|r| r.name.as_str()).collect();
        let mut missing = BTreeMap::new();
        let mut check = |block: &Block, place: String| {
            walk_exprs(block, &mut |expr| {
                if let Expr::Field(object, name) = expr
                    && matches!(object.as_ref(), Expr::Name(n) if n == ROUTINES)
                    && !own.contains(name.as_str())
                {
                    missing.entry(name.clone()).or_insert_with(|| place.clone());
                }
            });
        };
        for routine in &self.routines {
            check(&routine.body, format!("routine {}", routine.name));
        }
        for section in self.sections.iter().chain(&self.rewrites) {
            match &section.body {
                SectionBody::Function { body, .. } => {
                    check(body, format!("section {:#06x}", section.id))
                }
                SectionBody::Routine(_) => {
                    return Err(Error::Invalid(format!(
                        "section {:#06x} of a patch must be a function",
                        section.id
                    )));
                }
            }
        }
        match missing.into_iter().next() {
            Some((name, place)) => Err(Error::Invalid(format!(
                "{place} calls routines.{name}, which the patch does not have"
            ))),
            None => Ok(()),
        }
    }

    /// Copies a section of another file (the module, or a patch below) into this patch as a
    /// function, with private copies of the routines it reaches. A routine this patch already
    /// has with the same code is shared; one with other code is copied under a new name.
    pub fn take_section(&mut self, from: &StoryFile, id: u16) -> Result<()> {
        let Some(block) = from.section_block(id) else {
            return Err(Error::Invalid(format!(
                "script {} has no section {id:#06x}",
                from.script
            )));
        };
        let mut renames = BTreeMap::new();
        for name in from.reached_routines(id) {
            let routine = from.routine(&name).expect("reached routines exist");
            let target = match self.routine(&name) {
                None => name.clone(),
                Some(own) if own.body == routine.body => continue,
                Some(_) => self.free_routine_name(&name),
            };
            if target != name {
                renames.insert(name.clone(), target.clone());
            }
            self.routines.push(Routine {
                name: target,
                leading: Vec::new(),
                body: routine.body.clone(),
            });
            self.has_routines = true;
        }
        let rename = |name: &str| renames.get(name).cloned();
        let copied: Vec<String> = from
            .reached_routines(id)
            .into_iter()
            .map(|name| renames.get(&name).cloned().unwrap_or(name))
            .collect();
        for routine in &mut self.routines {
            if copied.contains(&routine.name) {
                rename_routines(&mut routine.body, &rename);
            }
        }
        let mut body = block.clone();
        rename_routines(&mut body, &rename);
        let params = match &from.section(id).expect("found").body {
            SectionBody::Function { params, .. } => params.clone(),
            SectionBody::Routine(_) => vec!["original".to_owned()],
        };
        let section = Section {
            id,
            body: SectionBody::Function { params, body },
        };
        match self.sections.iter_mut().find(|s| s.id == id) {
            Some(known) => *known = section,
            None => self.sections.push(section),
        }
        self.sort_routines();
        Ok(())
    }

    /// A routine name this file does not use yet, from a wanted one.
    pub fn free_routine_name(&self, wanted: &str) -> String {
        (2..)
            .map(|n| format!("{wanted}_{n}"))
            .find(|name| self.routine(name).is_none())
            .expect("a free name")
    }

    /// Keeps the routines in name order, as the emitter's offsets order them.
    fn sort_routines(&mut self) {
        self.routines.sort_by(|a, b| a.name.cmp(&b.name));
    }

    /// The body of a patch's section, to edit.
    pub fn section_body_mut(&mut self, id: u16) -> Option<&mut Block> {
        let index = self.sections.iter().position(|s| s.id == id)?;
        match &self.sections[index].body {
            SectionBody::Routine(name) => {
                let name = name.clone();
                self.routine_mut(&name).map(|routine| &mut routine.body)
            }
            SectionBody::Function { .. } => match &mut self.sections[index].body {
                SectionBody::Function { body, .. } => Some(body),
                SectionBody::Routine(_) => None,
            },
        }
    }

    /// Removes a section from a patch, and the routines only it reached.
    pub fn remove_section(&mut self, id: u16) {
        self.sections.retain(|section| section.id != id);
        self.drop_unreached_routines();
        if self.routines.is_empty() {
            self.has_routines = false;
        }
    }
}
