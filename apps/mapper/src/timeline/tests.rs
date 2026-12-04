use super::lanes::short;
use super::*;

#[test]
fn a_path_reads_like_the_editor_numbers_lines() {
    assert_eq!(path_text(&StmtPath::top(2)), "#3");
    assert_eq!(path_text(&StmtPath::top(1).child(0, 4)), "#2.1.5");
}

#[test]
fn a_block_shows_its_command_without_the_family() {
    assert_eq!(short("entity_walk_to"), "walk_to");
    assert_eq!(short("delay"), "delay");
}
