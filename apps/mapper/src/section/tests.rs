use super::*;

#[test]
fn inserts_after_the_selection_or_before_the_end() {
    let block = parse_chunk(
        "if story.trigger(1) then\n  story.delay(1)\nend\nstory.delay(2)\nreturn ENDED\n",
    )
    .unwrap();
    assert_eq!(insertion_point(&block, None, false), StmtPath::top(2));
    let first = StmtPath::top(0);
    assert_eq!(
        insertion_point(&block, Some(&first), false),
        StmtPath::top(1)
    );
    assert_eq!(
        insertion_point(&block, Some(&first), true),
        first.child(0, 0)
    );
    let empty = StmtPath::top(1).child(0, 0);
    assert_eq!(insertion_point(&block, Some(&empty), false), empty);
}

#[test]
fn a_routine_call_names_its_routine() {
    let block = parse_chunk(
        "if routines.at_0010() == ENDED then return ENDED end\nreturn routines.at_0020()\nstory.delay(1)\n",
    )
    .unwrap();
    assert_eq!(routine_of(&block[0]), Some("at_0010"));
    assert_eq!(routine_of(&block[1]), Some("at_0020"));
    assert_eq!(routine_of(&block[2]), None);
    assert_eq!(quoted(Some("a\nb"), "k"), "«a b»");
    assert_eq!(quoted(None, "k"), "k");
}
