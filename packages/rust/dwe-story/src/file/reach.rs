//! Which routines the sections reach, and dropping the rest.

use super::*;

impl StoryFile {
    /// The routines a section reaches, in the order they are first called, transitively.
    pub fn reached_routines(&self, id: u16) -> Vec<String> {
        match self.section(id) {
            Some(section) => self.reached_from(section),
            None => Vec::new(),
        }
    }

    fn reached_from(&self, section: &Section) -> Vec<String> {
        let block = match &section.body {
            SectionBody::Routine(name) => self.routine(name).map(|routine| &routine.body),
            SectionBody::Function { body, .. } => Some(body),
        };
        let Some(block) = block else {
            return Vec::new();
        };
        let mut reached = Vec::new();
        let mut seen = BTreeSet::new();
        if let SectionBody::Routine(name) = &section.body {
            seen.insert(name.clone());
        }
        let mut pending = vec![block];
        while let Some(block) = pending.pop() {
            let mut called = Vec::new();
            walk_exprs(block, &mut |expr| {
                if let Expr::Field(object, name) = expr
                    && matches!(object.as_ref(), Expr::Name(n) if n == ROUTINES)
                {
                    called.push(name.clone());
                }
            });
            for name in called {
                if seen.insert(name.clone())
                    && let Some(routine) = self.routine(&name)
                {
                    reached.push(name);
                    pending.push(&routine.body);
                }
            }
        }
        reached
    }

    /// The sections whose code reaches a routine.
    pub fn sections_reaching(&self, routine: &str) -> Vec<u16> {
        self.sections
            .iter()
            .filter(|section| {
                matches!(&section.body, SectionBody::Routine(name) if name == routine)
                    || self
                        .reached_routines(section.id)
                        .iter()
                        .any(|n| n == routine)
            })
            .map(|section| section.id)
            .collect()
    }

    /// Drops the routines no section reaches.
    pub fn drop_unreached_routines(&mut self) {
        let mut used = BTreeSet::new();
        for section in self.sections.iter().chain(&self.rewrites) {
            if let SectionBody::Routine(name) = &section.body {
                used.insert(name.clone());
            }
            used.extend(self.reached_from(section));
        }
        self.routines.retain(|routine| used.contains(&routine.name));
    }
}
