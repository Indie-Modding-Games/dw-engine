//! Synthetic content for the tests of the mapper's crates (feature `testing`): neutral ids,
//! numbers and lines, written into a temporary folder the way the packs lay them out.

mod content;
mod map;
mod story;

pub use content::{DOOR_AND_TOILET, TableMap, TestContent, add_mod_pack, open, write};
pub use map::{Grid, TestMap, TestNpc, TestWarp};
pub use story::{Section, map_head, story_script};
