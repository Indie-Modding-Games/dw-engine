use super::*;

fn event(kind: EventKind, section: u16) -> Event {
    Event {
        kind,
        script: 12,
        section,
        cells: Vec::new(),
        exists: true,
        patched_by: None,
        jumps: Vec::new(),
    }
}

#[test]
fn the_filter_reads_kind_script_and_section() {
    let step = event(EventKind::Step, 0x33);
    assert!(matches_filter("", &step));
    assert!(matches_filter("step", &step));
    assert!(matches_filter("0x33", &step));
    assert!(matches_filter("51", &step));
    assert!(!matches_filter("button", &step));
    assert_eq!(section_tag(&step), "0x33");
}
