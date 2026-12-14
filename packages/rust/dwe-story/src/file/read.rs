//! Reading a module or a patch: its locals, routines and returned sections.

use super::*;

const NO_SECTIONS: &str = "the file does not return { script = <id>, sections = { ... } }";

impl StoryFile {
    /// Reads a module or a patch.
    pub fn parse(code: &str) -> Result<Self> {
        let mut file = Self {
            preamble: Block::new(),
            has_routines: false,
            routines: Vec::new(),
            script: 0,
            sections: Vec::new(),
            rewrites: Vec::new(),
        };
        let mut leading = Vec::new();
        let mut returned = false;
        for stmt in parse_chunk(code)? {
            if returned {
                if matches!(stmt.kind, StmtKind::Comment(_)) {
                    continue;
                }
                return Err(Error::Invalid("code after the returned table".to_owned()));
            }
            match stmt.kind {
                StmtKind::Comment(text) if file.has_routines => leading.push(text),
                StmtKind::Local {
                    ref name,
                    value: Expr::Table(ref fields),
                    ..
                } if name == ROUTINES && fields.is_empty() => file.open_routines()?,
                StmtKind::Function {
                    table,
                    name,
                    params,
                    body,
                } => {
                    let leading = std::mem::take(&mut leading);
                    file.add_routine(
                        &table,
                        &params,
                        Routine {
                            name,
                            leading,
                            body,
                        },
                    )?;
                }
                StmtKind::Return(values) => {
                    file.read_return(&values)?;
                    returned = true;
                }
                kind if !file.has_routines && file.routines.is_empty() => {
                    file.preamble.push(Stmt {
                        kind,
                        comment: stmt.comment,
                        line: stmt.line,
                    })
                }
                _ => {
                    return Err(Error::Invalid(
                        "a statement between the routines that is not a routine".to_owned(),
                    ));
                }
            }
        }
        if !returned {
            return Err(Error::Invalid(NO_RETURN.to_owned()));
        }
        Ok(file)
    }

    /// `local routines = {}`: the comments between the locals and the table were the preamble's.
    fn open_routines(&mut self) -> Result<()> {
        if self.has_routines {
            return Err(Error::Invalid("two `local routines = {}`".to_owned()));
        }
        self.has_routines = true;
        Ok(())
    }

    fn add_routine(&mut self, table: &str, params: &[String], routine: Routine) -> Result<()> {
        let name = &routine.name;
        if table != ROUTINES || !self.has_routines {
            return Err(Error::Invalid(format!(
                "function {table}.{name} is not in a `local routines = {{}}` table"
            )));
        }
        if !params.is_empty() {
            return Err(Error::Invalid(format!("routine {name} takes parameters")));
        }
        if self.routine(name).is_some() {
            return Err(Error::Invalid(format!("routine {name} is there twice")));
        }
        self.routines.push(routine);
        Ok(())
    }

    fn read_return(&mut self, values: &[Expr]) -> Result<()> {
        let [Expr::Table(fields)] = values else {
            return Err(Error::Invalid(NO_RETURN.to_owned()));
        };
        self.read_returned(fields)
    }

    fn read_returned(&mut self, fields: &[TableField]) -> Result<()> {
        let mut script = None;
        let mut sections = None;
        let mut rewrites = None;
        for field in fields {
            match field {
                TableField::Named(name, value) if name == "script" => {
                    script = value
                        .as_number()
                        .and_then(|number| u16::try_from(number).ok());
                    if script.is_none() {
                        return Err(Error::Invalid(
                            "a script that is not a number from 0 to 65535".to_owned(),
                        ));
                    }
                }
                TableField::Named(name, Expr::Table(entries)) if name == "sections" => {
                    sections = Some(entries)
                }
                TableField::Named(name, Expr::Table(entries)) if name == "rewrites" => {
                    rewrites = Some(entries)
                }
                _ => {
                    return Err(Error::Invalid(
                        "the returned table has only script, sections and rewrites".to_owned(),
                    ));
                }
            }
        }
        let Some(script) = script else {
            return Err(Error::Invalid(NO_SECTIONS.to_owned()));
        };
        if sections.is_none() && rewrites.is_none() {
            return Err(Error::Invalid(NO_SECTIONS.to_owned()));
        }
        self.script = script;
        self.sections = self.read_entries(sections.map_or(&[][..], |e| e.as_slice()), false)?;
        self.rewrites = self.read_entries(rewrites.map_or(&[][..], |e| e.as_slice()), true)?;
        Ok(())
    }

    fn read_entries(&self, entries: &[TableField], rewrites: bool) -> Result<Vec<Section>> {
        let mut read: Vec<Section> = Vec::new();
        for entry in entries {
            let TableField::Keyed(key, value) = entry else {
                return Err(Error::Invalid(
                    "a section that is not [<id>] = ...".to_owned(),
                ));
            };
            let Some(id) = key.as_number().and_then(|n| u16::try_from(n).ok()) else {
                return Err(Error::Invalid(
                    "a section that is not a number from 0 to 65535".to_owned(),
                ));
            };
            if read.iter().any(|section| section.id == id) {
                return Err(Error::Invalid(format!("section {id:#06x} is there twice")));
            }
            let body = match value {
                Expr::Field(object, name) if matches!(object.as_ref(), Expr::Name(n) if n == ROUTINES) =>
                {
                    if self.routine(name).is_none() {
                        return Err(Error::Invalid(format!(
                            "section {id:#06x} names routine {name}, which is not there"
                        )));
                    }
                    SectionBody::Routine(name.clone())
                }
                Expr::Function { params, .. } if rewrites && !params.is_empty() => {
                    return Err(Error::Invalid(format!(
                        "rewrite {id:#06x} has a parameter: a rewrite has no original"
                    )));
                }
                Expr::Function { params, body } => SectionBody::Function {
                    params: params.clone(),
                    body: body.clone(),
                },
                _ => {
                    return Err(Error::Invalid(format!(
                        "section {id:#06x} is neither routines.<name> nor function(original) ... end"
                    )));
                }
            };
            read.push(Section { id, body });
        }
        Ok(read)
    }
}
