//! The tools that talk to a linked game.

use super::*;

pub(super) fn live(server: &mut Server) -> Result<&mut mapper_live::LiveClient, String> {
    server
        .live
        .as_mut()
        .ok_or_else(|| "no game is linked: live_connect first".to_owned())
}

pub(super) fn live_status(server: &mut Server) -> Result<Value, String> {
    let client = live(server)?;
    let status = client.status().map_err(|error| error.to_string())?;
    let story = client.story_state().ok();
    Ok(json!({
        "mode": status.mode,
        "map": status.map,
        "tick": status.tick,
        "paused": status.paused,
        "story": story.map(|story| json!({
            "busy": story.busy,
            "map_script": story.map_script,
            "sections": story.sections.iter().map(|section| format!("{}:{}", section.script, section.section)).collect::<Vec<_>>(),
            "stage": story.stage,
        })),
    }))
}

pub(super) fn probar_evento(server: &mut Server, arguments: &Value) -> Result<Value, String> {
    open(server, string(arguments, "map")?)?;
    let script: u16 = small(arguments, "script")?;
    let section: u16 = small(arguments, "section")?;
    let event = server
        .mapper
        .events()
        .iter()
        .find(|event| event.script == script && event.section == section)
        .cloned()
        .ok_or_else(|| format!("the map runs no section {script}:{section}"))?;
    let plan = server.mapper.test_plan(&event);
    let client = live(server)?;
    let mut written = Vec::new();
    for need in &plan.writes {
        let write = match *need {
            dwe_story::needs::Need::Trigger { number, on } => mapper_live::StoryWrite::Trigger {
                number: u32::try_from(number).map_err(|_| "a trigger out of range")?,
                on,
            },
            dwe_story::needs::Need::Var { number, value } => mapper_live::StoryWrite::Variable {
                number: u32::try_from(number).map_err(|_| "a variable out of range")?,
                value: u8::try_from(value).map_err(|_| "a value out of range")?,
            },
        };
        client.story_set(write).map_err(|error| error.to_string())?;
        written.push(format!("{write:?}"));
    }
    if let Some(place) = &plan.place {
        client.place(place).map_err(|error| error.to_string())?;
    }
    let sent = client
        .story_run(&mapper_live::StoryRun {
            script,
            section,
            code: None,
        })
        .map_err(|error| error.to_string())?;
    Ok(
        json!({"map": plan.map, "written": written, "place": plan.place,
              "still_needed": plan.others, "started": sent}),
    )
}

pub(super) fn play_from(server: &mut Server, arguments: &Value) -> Result<Value, String> {
    let (script, section) = story::open_section(server, arguments)?;
    let index: usize = small(arguments, "statement")?;
    let at = StmtPath {
        blocks: Vec::new(),
        index,
    };
    let sent = server.mapper.play_from_here(&at)?;
    let client = live(server)?;
    let taken = client
        .story_run(&mapper_live::StoryRun {
            script,
            section,
            code: Some(sent.code.clone()),
        })
        .map_err(|error| error.to_string())?;
    Ok(json!({"script": script, "section": section, "statement": index, "sent": taken}))
}
