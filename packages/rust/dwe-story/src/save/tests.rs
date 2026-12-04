use super::*;
use crate::ast::Expr;
use crate::edit::{StmtPath, call_of_mut, insert, stmt_at};

const MODULE: &str = include_str!("../../../../session/tests/data/written_story/story/900.lua");

struct Packs {
    dir: tempfile::TempDir,
}

impl Packs {
    fn new() -> Self {
        let packs = Self {
            dir: tempfile::tempdir().unwrap(),
        };
        packs.pack("base", "base", 0);
        packs.file("base/story/900.lua", MODULE);
        packs.file("base/text/en/story_900.yaml", "text.0042: \"Hello\"\n");
        packs.pack("mine", "mods", 0);
        packs
    }

    fn file(&self, path: &str, text: &str) {
        let path = self.dir.path().join(path);
        std::fs::create_dir_all(path.parent().unwrap()).unwrap();
        std::fs::write(path, text).unwrap();
    }

    fn pack(&self, id: &str, layer: &str, priority: i32) {
        self.file(
            &format!("{id}/pack.yaml"),
            &format!("id: {id}\nversion: 1.0.0\nlayer: {layer}\npriority: {priority}\n"),
        );
    }

    fn mount(&self, ids: &[&str]) -> Vfs {
        let locations: Vec<_> = ids
            .iter()
            .map(|id| dwe_pack::PackLocation {
                root: self.dir.path().join(id),
                origin: dwe_pack::PackOrigin::Engine,
            })
            .collect();
        Vfs::mount(&locations).unwrap()
    }
}

fn target<'a>(vfs: &'a Vfs, id: &str) -> &'a MountedPack {
    vfs.packs().iter().find(|pack| pack.id() == id).unwrap()
}

/// Takes section 0x51 of the module into the patch and gives its line another key.
fn edited(patches: &StoryPatches, vfs: &Vfs) -> ScriptDraft {
    let base = starting_patch(patches, "mine", 900);
    let mut file = base.clone();
    let loaded = LoadedScript::load(vfs, patches, 900);
    let (_, module) = loaded.module.as_ref().unwrap();
    file.take_section(module, 0x51).unwrap();
    let body = file.section_body_mut(0x51).unwrap();
    let mut line = stmt_at(body, &StmtPath::top(2)).unwrap().clone();
    call_of_mut(&mut line).unwrap().1[0] = Expr::Str("story_900.text.0200".to_owned());
    crate::edit::replace(body, &StmtPath::top(2), line);
    ScriptDraft { file, base }
}

#[test]
fn writes_a_new_patch_and_the_line() {
    let packs = Packs::new();
    let vfs = packs.mount(&["base", "mine"]);
    let patches = StoryPatches::load(&vfs);
    let scripts = BTreeMap::from([(900, edited(&patches, &vfs))]);
    let texts = BTreeMap::from([("story_900.text.0200".to_owned(), "Bye".to_owned())]);
    let plan = plan_story_save(&vfs, &patches, target(&vfs, "mine"), &scripts, &texts, "");
    assert!(plan.problems.is_empty(), "{:?}", plan.problems);
    assert!(plan.warps_changed.is_empty());
    let root = packs.dir.path().join("mine");
    assert_eq!(plan.changes.len(), 2);
    assert_eq!(
        plan.changes[0].path,
        root.join("story/patches/mine_900.lua")
    );
    let patch = plan.changes[0].text.as_deref().unwrap();
    assert!(patch.starts_with("-- story/patches/mine_900.lua: written by dwe-mapper\n"));
    assert!(patch.contains("story.show_textbox(\"story_900.text.0200\")"));
    assert!(patch.contains("function routines.at_0100()"));
    assert!(!patch.contains("at_0080"));
    assert_eq!(plan.changes[1].path, root.join("text/en/story_900.yaml"));
    assert_eq!(
        plan.changes[1].text.as_deref(),
        Some("text.0200: \"Bye\"\n")
    );

    // Written, the stack runs the patch's section and the line is the pack's.
    dwe_map::save::write_changes(&plan.changes).unwrap();
    let vfs = packs.mount(&["base", "mine"]);
    let patches = StoryPatches::load(&vfs);
    let loaded = LoadedScript::load(&vfs, &patches, 900);
    assert_eq!(
        loaded.patched_by(0x51),
        Some("mine:story/patches/mine_900".to_owned())
    );
    assert_eq!(loaded.patched_by(0x52), None);
    let mut texts = crate::StoryTexts::new("");
    texts.load_table(&vfs, "story_900");
    assert_eq!(texts.text("story_900.text.0200"), Some("Bye"));
    assert_eq!(texts.text("story_900.text.0042"), Some("Hello"));
}

#[test]
fn a_draft_runs_in_the_packs_place() {
    let packs = Packs::new();
    packs.pack("top", "mods", 5);
    packs.file(
        "top/story/patches/top_900.lua",
        "return {\n  script = 900,\n  sections = {\n    [0x0052] = function(original)\n      return original()\n    end,\n  },\n}\n",
    );
    let vfs = packs.mount(&["base", "mine", "top"]);
    let patches = StoryPatches::load(&vfs);
    let draft = edited(&patches, &vfs);
    let shown = patches.with_draft(&vfs, "mine", &draft.file);
    let loaded = LoadedScript::load(&vfs, &shown, 900);
    assert_eq!(
        loaded.patched_by(0x51),
        Some("mine:story/patches/mine_900".to_owned())
    );
    assert_eq!(
        loaded.patched_by(0x52),
        Some("top:story/patches/top_900".to_owned())
    );
    assert_eq!(loaded.patches[0].0.pack, "mine");
    // A draft for a pack that is not mounted runs on top.
    let shown = patches.with_draft(&vfs, "elsewhere", &draft.file);
    let loaded = LoadedScript::load(&vfs, &shown, 900);
    assert_eq!(loaded.patches.last().unwrap().0.pack, "elsewhere");
    assert_eq!(
        loaded.patched_by(0x51),
        Some("elsewhere:story/patches/elsewhere_900".to_owned())
    );
    // An empty draft leaves the stack as it was.
    let empty = StoryFile::new_patch(900, "x");
    assert_eq!(patches.with_draft(&vfs, "mine", &empty).patches.len(), 1);
}

#[test]
fn merges_with_a_patch_that_changed_since() {
    let packs = Packs::new();
    let vfs = packs.mount(&["base", "mine"]);
    let patches = StoryPatches::load(&vfs);
    let draft = edited(&patches, &vfs);
    // Someone else writes the pack's patch of the script meanwhile, with another section.
    packs.file(
        "mine/story/patches/mine_900.lua",
        "local story <const> = story\nreturn {\n  script = 900,\n  sections = {\n    [0x0052] = function(original)\n      story.set_trigger(9)\n      return original()\n    end,\n  },\n}\n",
    );
    let vfs = packs.mount(&["base", "mine"]);
    let patches = StoryPatches::load(&vfs);
    let scripts = BTreeMap::from([(900, draft)]);
    let plan = plan_story_save(
        &vfs,
        &patches,
        target(&vfs, "mine"),
        &scripts,
        &BTreeMap::new(),
        "",
    );
    assert!(plan.problems.is_empty(), "{:?}", plan.problems);
    let patch = plan.changes[0].text.as_deref().unwrap();
    assert!(patch.contains("[0x0051] = function(original)"));
    assert!(patch.contains("[0x0052] = function(original)"));
    assert!(patch.contains("story.set_trigger(9)"));
}

#[test]
fn warns_of_a_higher_patch_and_notes_warps() {
    let packs = Packs::new();
    packs.pack("top", "mods", 5);
    packs.file(
        "top/story/patches/top_900.lua",
        "return {\n  script = 900,\n  sections = {\n    [0x0051] = function(original)\n      return original()\n    end,\n  },\n}\n",
    );
    let vfs = packs.mount(&["base", "mine", "top"]);
    let patches = StoryPatches::load(&vfs);
    let mut draft = edited(&patches, &vfs);
    let body = draft.file.section_body_mut(0x51).unwrap();
    let mut warp = crate::edit::new_command(crate::commands::command("warp_to").unwrap());
    call_of_mut(&mut warp).unwrap().1[0] = Expr::Number(3);
    insert(body, &StmtPath::top(3), warp);
    let scripts = BTreeMap::from([(900, draft)]);
    let plan = plan_story_save(
        &vfs,
        &patches,
        target(&vfs, "mine"),
        &scripts,
        &BTreeMap::new(),
        "",
    );
    assert!(!plan.has_errors());
    assert!(
        matches!(&plan.problems[..], [StoryProblem::Warning(text)] if text.contains("top:story/patches/top_900"))
    );
    assert_eq!(plan.warps_changed, vec![900]);
}

#[test]
fn a_patch_without_sections_is_removed() {
    let packs = Packs::new();
    packs.file(
        "mine/story/patches/mine_900.lua",
        "return {\n  script = 900,\n  sections = {\n    [0x0052] = function(original)\n      return original()\n    end,\n  },\n}\n",
    );
    let vfs = packs.mount(&["base", "mine"]);
    let patches = StoryPatches::load(&vfs);
    let base = starting_patch(&patches, "mine", 900);
    let mut file = base.clone();
    file.remove_section(0x52);
    let scripts = BTreeMap::from([(900, ScriptDraft { file, base })]);
    let plan = plan_story_save(
        &vfs,
        &patches,
        target(&vfs, "mine"),
        &scripts,
        &BTreeMap::new(),
        "",
    );
    assert_eq!(plan.changes.len(), 1);
    assert_eq!(plan.changes[0].text, None);
}
