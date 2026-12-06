use super::*;

/// The synthetic module of packages/session/tests/data/written_story.
pub(crate) const MODULE: &str =
    include_str!("../../../../../packages/session/tests/data/written_story/story/900.lua");

#[test]
fn reads_a_module() {
    let file = StoryFile::parse(MODULE).unwrap();
    assert_eq!(file.script, 900);
    assert_eq!(file.routines.len(), 3);
    assert_eq!(file.routines[0].leading, vec!["section 0x0051".to_owned()]);
    assert_eq!(file.sections.len(), 2);
    assert_eq!(file.reached_routines(0x51), vec!["at_0100".to_owned()]);
    assert_eq!(file.sections_reaching("at_0100"), vec![0x51, 0x52]);
    assert_eq!(file.write(), MODULE);
}

#[test]
fn takes_a_section_with_its_routines() {
    let module = StoryFile::parse(MODULE).unwrap();
    let mut patch = StoryFile::new_patch(900, "test");
    patch.take_section(&module, 0x51).unwrap();
    assert!(patch.check_patch().is_ok());
    assert_eq!(patch.routines.len(), 1);
    // A routine with other code under the same name is copied under a new one.
    patch.routine_mut("at_0100").unwrap().body.clear();
    patch.take_section(&module, 0x52).unwrap();
    assert_eq!(patch.routines.len(), 2);
    assert_eq!(patch.routines[1].name, "at_0100_2");
    let text = patch.write();
    assert!(text.contains("return routines.at_0100_2()"), "{text}");
    assert_eq!(StoryFile::parse(&text).unwrap(), patch);
    patch.remove_section(0x52);
    assert_eq!(patch.routines.len(), 1);
}

#[test]
fn a_patch_cannot_reach_the_module() {
    let patch = StoryFile::parse(
        "return { script = 1, sections = { [1] = function() return routines.at_0010() end } }",
    )
    .unwrap();
    assert_eq!(
        patch.check_patch().unwrap_err().to_string(),
        "section 0x0001 calls routines.at_0010, which the patch does not have"
    );
}
