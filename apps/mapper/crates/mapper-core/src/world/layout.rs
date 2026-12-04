//! Where to draw each map: a force layout from a start where each area's maps sit together, with
//! the areas on a grid in the order a walk from the start map meets them.

use super::*;

impl WorldGraph {
    /// Where to draw each map. The same graph always gives the same places. `pinned` maps stay
    /// where they are and the others settle around them.
    pub fn layout(&self, pinned: &BTreeMap<String, [i32; 2]>) -> BTreeMap<String, Vec2> {
        let index: HashMap<&str, usize> = self
            .nodes
            .iter()
            .enumerate()
            .map(|(i, node)| (node.id.as_str(), i))
            .collect();
        if self.nodes.is_empty() {
            return BTreeMap::new();
        }
        let grid = AreaGrid::new(self.area_order(&index));
        let mut positions = self.start_positions(&index, &grid, pinned);
        let forces = Forces {
            links: self.links(&index),
            area_of: self.nodes.iter().map(|node| node.area_index).collect(),
            grid: &grid,
        };
        let fixed: Vec<bool> = self
            .nodes
            .iter()
            .map(|node| pinned.contains_key(&node.id))
            .collect();
        let mut temperature = LINK_LENGTH;
        for _ in 0..LAYOUT_STEPS {
            let pushes = forces.on(&positions);
            move_free(&mut positions, &pushes, &fixed, temperature);
            temperature = (temperature * 0.985).max(1.0);
        }
        self.nodes
            .iter()
            .zip(positions)
            .map(|(node, position)| (node.id.clone(), position))
            .collect()
    }

    /// Areas in the order a walk from the start meets them, then the rest by index.
    fn area_order(&self, index: &HashMap<&str, usize>) -> Vec<i32> {
        let mut order: Vec<i32> = Vec::new();
        let start = self
            .start
            .as_ref()
            .map(|(map, _)| map.as_str())
            .filter(|map| index.contains_key(map))
            .unwrap_or(&self.nodes[0].id);
        let mut queue = VecDeque::from([start]);
        let mut seen = BTreeSet::from([start]);
        while let Some(map) = queue.pop_front() {
            let area = self.nodes[index[map]].area_index;
            if !order.contains(&area) {
                order.push(area);
            }
            for edge in self.edges.iter().filter(|edge| edge.from == map) {
                if index.contains_key(edge.to.as_str()) && seen.insert(edge.to.as_str()) {
                    queue.push_back(edge.to.as_str());
                }
            }
        }
        for area in self.areas().into_keys() {
            if !order.contains(&area) {
                order.push(area);
            }
        }
        order
    }

    /// Each area's maps on a small circle around its centre, by id; pinned maps where they are.
    fn start_positions(
        &self,
        index: &HashMap<&str, usize>,
        grid: &AreaGrid,
        pinned: &BTreeMap<String, [i32; 2]>,
    ) -> Vec<Vec2> {
        let mut positions = vec![Vec2::ZERO; self.nodes.len()];
        for (area, (_, maps)) in &self.areas() {
            let centre = grid.centre(*area);
            let radius = 30.0 * (maps.len() as f32).sqrt();
            for (slot, map) in maps.iter().enumerate() {
                let angle = slot as f32 / maps.len() as f32 * std::f32::consts::TAU;
                positions[index[map]] = centre + radius * Vec2::new(angle.cos(), angle.sin());
            }
        }
        for (i, node) in self.nodes.iter().enumerate() {
            if let Some([x, y]) = pinned.get(&node.id) {
                positions[i] = Vec2::new(*x as f32, *y as f32);
            }
        }
        positions
    }

    /// The pairs of maps an edge joins, each once.
    fn links(&self, index: &HashMap<&str, usize>) -> BTreeSet<(usize, usize)> {
        self.edges
            .iter()
            .filter_map(|edge| {
                let (a, b) = (
                    *index.get(edge.from.as_str())?,
                    *index.get(edge.to.as_str())?,
                );
                (a != b).then(|| (a.min(b), a.max(b)))
            })
            .collect()
    }
}

/// The areas on a grid, in their order.
struct AreaGrid {
    order: Vec<i32>,
    columns: usize,
}

impl AreaGrid {
    fn new(order: Vec<i32>) -> Self {
        let columns = (order.len() as f32).sqrt().ceil().max(1.0) as usize;
        Self { order, columns }
    }

    fn centre(&self, area: i32) -> Vec2 {
        let slot = self.order.iter().position(|&a| a == area).unwrap_or(0);
        Vec2::new(
            (slot % self.columns) as f32 * AREA_SPACING,
            (slot / self.columns) as f32 * AREA_SPACING,
        )
    }
}

/// What pushes the maps in one step: maps push each other apart, links pull, and each area's
/// centre holds its maps.
struct Forces<'a> {
    links: BTreeSet<(usize, usize)>,
    area_of: Vec<i32>,
    grid: &'a AreaGrid,
}

impl Forces<'_> {
    fn on(&self, positions: &[Vec2]) -> Vec<Vec2> {
        let mut forces = vec![Vec2::ZERO; positions.len()];
        self.push_apart(positions, &mut forces);
        for &(a, b) in &self.links {
            let delta = positions[b] - positions[a];
            let distance = delta.length().max(1.0);
            let pull = delta / distance * (distance * distance / LINK_LENGTH) * 0.5;
            forces[a] += pull;
            forces[b] -= pull;
        }
        for (i, force) in forces.iter_mut().enumerate() {
            *force += (self.grid.centre(self.area_of[i]) - positions[i]) * 0.05;
        }
        forces
    }

    /// Maps near each other push apart; maps of other areas reach twice as far.
    fn push_apart(&self, positions: &[Vec2], forces: &mut [Vec2]) {
        let count = positions.len();
        for a in 0..count {
            for b in a + 1..count {
                let delta = positions[a] - positions[b];
                let distance = delta.length().max(1.0);
                let reach = if self.area_of[a] == self.area_of[b] {
                    LINK_LENGTH
                } else {
                    LINK_LENGTH * 2.0
                };
                if distance > reach * 4.0 {
                    continue;
                }
                let push = delta / distance * (reach * reach / distance);
                forces[a] += push;
                forces[b] -= push;
            }
        }
    }
}

/// Moves each map that is not pinned along its force, at most `temperature` far.
fn move_free(positions: &mut [Vec2], forces: &[Vec2], fixed: &[bool], temperature: f32) {
    for (i, &force) in forces.iter().enumerate() {
        if fixed[i] {
            continue;
        }
        let length = force.length();
        if length > 0.0 {
            positions[i] += force / length * length.min(temperature);
        }
    }
}
