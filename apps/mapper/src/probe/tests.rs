use super::*;

#[test]
fn a_diff_lists_what_changed() {
    let before = Snapshot {
        triggers: vec![1, 5],
        variables: vec![(2, 3), (4, 1)],
    };
    let after = Snapshot {
        triggers: vec![5, 9],
        variables: vec![(2, 3), (7, 2)],
    };
    let diff = StoryDiff::between(&before, &after);
    assert_eq!(diff.triggers, vec![(1, false), (9, true)]);
    assert_eq!(diff.variables, vec![(4, 1, 0), (7, 0, 2)]);
    assert!(StoryDiff::between(&before, &before).is_empty());
}

#[test]
fn writes_that_do_not_fit_are_left_out() {
    assert_eq!(
        story_write(Need::Var {
            number: 3,
            value: 300
        }),
        None
    );
    assert_eq!(
        story_write(Need::Trigger {
            number: 4,
            on: true
        }),
        Some(StoryWrite::Trigger {
            number: 4,
            on: true
        })
    );
}
