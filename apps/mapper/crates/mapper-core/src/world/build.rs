//! Building the graph: the maps of the table, their exits and script warps, and the checks.

use super::*;

impl WorldGraph {
    /// Builds the graph of every map of the table that has data. `load` gives a script as it runs
    /// with the packs' patches (the events of a map name the sections that warp).
    pub fn build(source: &WorldSource<'_>, mut load: impl FnMut(u16) -> LoadedScript) -> Self {
        let mut graph = Self {
            start: field_start(source.vfs),
            ..Self::default()
        };
        let documents = graph.load_documents(source);
        graph.add_nodes(source, &documents);
        let mut checks = BTreeSet::new();
        for (id, document) in &documents {
            graph.add_exits(source, id, document, &documents, &mut checks);
            let events = MapEvents::build_with(
                &mut load,
                source.table,
                source.bands,
                document,
                source.table.find(id),
            );
            graph.add_script_warps(id, &events, &documents, &mut checks);
        }
        graph.edges.sort_by(|a, b| {
            (&a.from, &a.kind, &a.to, a.to_exit).cmp(&(&b.from, &b.kind, &b.to, b.to_exit))
        });
        graph.edges.dedup();
        graph.mark_two_way(&mut checks);
        graph.check_reachable(&mut checks);
        graph.checks = checks.into_iter().collect();
        graph
    }

    /// The documents of the table's maps that have data; those that fail go to `broken`.
    fn load_documents(&mut self, source: &WorldSource<'_>) -> BTreeMap<String, MapDocument> {
        let mut documents = BTreeMap::new();
        for entry in &source.table.maps {
            match document_of(source, &entry.id) {
                Some(Ok(document)) => {
                    documents.insert(entry.id.clone(), document);
                }
                Some(Err(error)) => self.broken.push((entry.id.clone(), error)),
                None => {}
            }
        }
        documents
    }

    fn add_nodes(&mut self, source: &WorldSource<'_>, documents: &BTreeMap<String, MapDocument>) {
        for (id, document) in documents {
            let entry = source.table.find(id);
            self.nodes.push(WorldNode {
                id: id.clone(),
                area: entry
                    .map(|entry| source.table.display_name(entry).to_owned())
                    .filter(|name| !name.is_empty())
                    .unwrap_or_else(|| text::unnamed_group().to_owned()),
                area_index: entry.map_or(-1, |entry| entry.loading_name),
                title: added_map_title(source.vfs, id),
                added: id.contains(':'),
                exits: document.warps.len(),
            });
        }
    }

    /// Marks the edges with a way back; an exit without one is a one-way note.
    fn mark_two_way(&mut self, checks: &mut BTreeSet<WorldCheck>) {
        let links: BTreeSet<(&str, &str)> = self
            .edges
            .iter()
            .map(|edge| (edge.from.as_str(), edge.to.as_str()))
            .collect();
        let two_way: Vec<bool> = self
            .edges
            .iter()
            .map(|edge| links.contains(&(edge.to.as_str(), edge.from.as_str())))
            .collect();
        for (edge, back) in self.edges.iter_mut().zip(two_way) {
            edge.two_way = back;
            if !back && edge.is_exit() && edge.from != edge.to {
                checks.insert(WorldCheck {
                    severity: Severity::Info,
                    map: edge.from.clone(),
                    kind: CheckKind::OneWay {
                        target: edge.to.clone(),
                    },
                    via: Some(edge.kind.clone()),
                });
            }
        }
    }

    /// A warning for each map the field's start does not reach.
    fn check_reachable(&self, checks: &mut BTreeSet<WorldCheck>) {
        let Some((start, _)) = &self.start else {
            return;
        };
        let reached = self.reachable_from(start);
        for node in self
            .nodes
            .iter()
            .filter(|node| !reached.contains(node.id.as_str()))
        {
            checks.insert(WorldCheck {
                severity: Severity::Warning,
                map: node.id.clone(),
                kind: CheckKind::Unreachable,
                via: None,
            });
        }
    }

    fn add_exits(
        &mut self,
        source: &WorldSource<'_>,
        id: &str,
        document: &MapDocument,
        documents: &BTreeMap<String, MapDocument>,
        checks: &mut BTreeSet<WorldCheck>,
    ) {
        for warp in &document.warps {
            let kind = EdgeKind::Exit { exit: warp.exit };
            let target = match warp_target(source.table, warp) {
                WarpTarget::Nowhere => {
                    // An id the table does not have, and no original index to fall back on.
                    if let Some(target) = &warp.target_map_id {
                        checks.insert(WorldCheck {
                            severity: Severity::Error,
                            map: id.to_owned(),
                            kind: CheckKind::MissingMap {
                                target: target.clone(),
                            },
                            via: Some(kind),
                        });
                    }
                    continue;
                }
                WarpTarget::Conflict => {
                    checks.insert(WorldCheck {
                        severity: Severity::Error,
                        map: id.to_owned(),
                        kind: CheckKind::MissingMap {
                            target: warp
                                .target_map_id
                                .clone()
                                .unwrap_or_else(|| warp.target_map.to_string()),
                        },
                        via: Some(kind),
                    });
                    continue;
                }
                WarpTarget::UnknownIdFallback(entry) => {
                    checks.insert(WorldCheck {
                        severity: Severity::Warning,
                        map: id.to_owned(),
                        kind: CheckKind::Fallback {
                            target: entry.id.clone(),
                        },
                        via: Some(kind.clone()),
                    });
                    entry.id.clone()
                }
                WarpTarget::Map(entry) => entry.id.clone(),
            };
            let cells = u8::try_from(warp.exit)
                .ok()
                .and_then(|exit| source.bands.exit_trigger(exit))
                .map_or(0, |trigger| {
                    document
                        .collision
                        .cells()
                        .filter(|&(_, value)| value == trigger)
                        .count()
                });
            // A leftover of the original: a map but no exit to arrive at, and no cell to walk in.
            if warp.target_exit < 0 && cells == 0 {
                continue;
            }
            self.add_edge(
                WorldEdge {
                    from: id.to_owned(),
                    to: target,
                    to_exit: warp.target_exit,
                    kind,
                    cells,
                    two_way: false,
                },
                documents,
                checks,
            );
        }
    }

    fn add_script_warps(
        &mut self,
        id: &str,
        events: &MapEvents,
        documents: &BTreeMap<String, MapDocument>,
        checks: &mut BTreeSet<WorldCheck>,
    ) {
        for event in &events.events {
            for jump in event.jumps.iter().filter(|jump| !jump.file_jump) {
                let kind = EdgeKind::Script {
                    script: event.script,
                    section: event.section,
                    guards: dwe_story::events::guards_text(&jump.guards),
                };
                let Some(target) = &jump.to_map else {
                    checks.insert(WorldCheck {
                        severity: Severity::Error,
                        map: id.to_owned(),
                        kind: CheckKind::MissingMap {
                            target: jump.map_index.to_string(),
                        },
                        via: Some(kind),
                    });
                    continue;
                };
                self.add_edge(
                    WorldEdge {
                        from: id.to_owned(),
                        to: target.clone(),
                        to_exit: i32::try_from(jump.exit).unwrap_or(-1),
                        kind,
                        cells: 0,
                        two_way: false,
                    },
                    documents,
                    checks,
                );
            }
        }
    }

    /// Adds an edge whose target exists, checking the exit it arrives through.
    fn add_edge(
        &mut self,
        edge: WorldEdge,
        documents: &BTreeMap<String, MapDocument>,
        checks: &mut BTreeSet<WorldCheck>,
    ) {
        let Some(target) = documents.get(&edge.to) else {
            checks.insert(WorldCheck {
                severity: Severity::Error,
                map: edge.from.clone(),
                kind: CheckKind::MissingMap {
                    target: edge.to.clone(),
                },
                via: Some(edge.kind),
            });
            return;
        };
        let Some(arrival) = target.warps.iter().find(|warp| warp.exit == edge.to_exit) else {
            checks.insert(WorldCheck {
                severity: Severity::Error,
                map: edge.from.clone(),
                kind: CheckKind::MissingExit {
                    target: edge.to.clone(),
                    exit: edge.to_exit,
                },
                via: Some(edge.kind),
            });
            return;
        };
        let cell = world::cell_at(world::to_world(arrival.spawn.into()));
        if target.collision.kind(cell) == CellKind::Blocked {
            checks.insert(WorldCheck {
                severity: Severity::Warning,
                map: edge.to.clone(),
                kind: CheckKind::ArrivalInWall { exit: edge.to_exit },
                via: None,
            });
        }
        self.edges.push(edge);
    }
}

/// A pack's own name for a map it added: `map_names.<name>` of `text/es/<pack>`.
pub fn added_map_title(vfs: &Vfs, id: &str) -> Option<String> {
    let (pack, name) = id.split_once(':')?;
    let asset = AssetId::parse(&format!("text/es/{pack}")).ok()?;
    let texts: BTreeMap<String, String> =
        serde_yaml_ng::from_str(&vfs.read_text(&asset).ok()?).ok()?;
    texts.get(&dwe_map::new_map::name_key(name)).cloned()
}
/// A map's document: the editor's as edited, else the stack's; none when the map has no data.
fn document_of(source: &WorldSource<'_>, id: &str) -> Option<Result<MapDocument, String>> {
    if let Some(open) = source.open.filter(|open| open.id == id) {
        return Some(Ok(open.clone()));
    }
    if let Ok(data) = dwe_map::load::map_data_id(id)
        && !source.vfs.contains(&data)
    {
        return None;
    }
    Some(dwe_map::load_map(source.vfs, id).map_err(|error| error.to_string()))
}
