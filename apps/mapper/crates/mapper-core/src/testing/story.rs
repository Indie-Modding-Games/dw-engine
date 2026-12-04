/// One section of a story script: its number, its routine and the routine's lines.
pub type Section<'a> = (u16, &'a str, &'a str);

/// A story script the way dwx writes it.
pub fn story_script(script: u32, sections: &[Section]) -> String {
    let mut text = format!(
        "-- dwx lua 3: script {script}, from script/dg/{script:03}\n\
         local story <const> = story\nlocal ENDED <const> = story.ENDED\n\
         local PLAYER <const> = story.PLAYER\nlocal PARTNER <const> = story.PARTNER\n\n\
         local routines = {{}}\n"
    );
    for (number, routine, lines) in sections {
        text +=
            &format!("\n-- section 0x{number:04x}\nfunction routines.{routine}()\n{lines}end\n");
    }
    text += &format!("\nreturn {{\n  script = {script},\n  sections = {{\n");
    for (number, routine, _) in sections {
        text += &format!("    [0x{number:04x}] = routines.{routine},\n");
    }
    text + "  },\n}\n"
}

/// Script 0: entering map 0 loads script 1.
pub fn map_head() -> String {
    story_script(
        0,
        &[(
            0x0000,
            "at_0010",
            "  story.set_script(1, 0) -- script, map\n  return ENDED -- end_section\n",
        )],
    )
}
