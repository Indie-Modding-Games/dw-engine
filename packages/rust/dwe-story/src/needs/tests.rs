use super::*;

#[test]
fn finds_what_gets_past_the_early_ends() {
    let file = StoryFile::parse(
        "local routines = {}\n\
         function routines.at_0010()\n\
           if story.trigger(3) or story.var(2) >= 5 then\n    return ENDED\n  end\n\
           if not story.trigger(4) then\n    return\n  elseif story.var(1) == 2 then\n    return ENDED\n  end\n\
           if story.has_item(7) then\n    return ENDED\n  end\n\
           story.set_trigger(9)\n\
           if story.trigger(5) then\n    return ENDED\n  end\n\
           return ENDED\n\
         end\n\
         return { script = 1, sections = { [0x0051] = routines.at_0010 } }\n",
    )
    .unwrap();
    let block = file.section_block(0x51).unwrap();
    let conditions = conditions(&file, block);
    assert_eq!(conditions.len(), 5);
    let needs = needs(&conditions);
    assert_eq!(
        needs.writes,
        vec![
            Need::Trigger {
                number: 3,
                on: false
            },
            Need::Trigger {
                number: 4,
                on: true
            },
            Need::Trigger {
                number: 5,
                on: false
            },
            Need::Var {
                number: 1,
                value: 0
            },
            Need::Var {
                number: 2,
                value: 4
            },
        ]
    );
    assert_eq!(needs.others.len(), 1);
}

#[test]
fn finds_what_reaches_a_statement() {
    let file = StoryFile::parse(
        "return { script = 1, sections = { [0x0051] = function(original)\n\
           if story.trigger(3) then\n    story.set_var(1, 1)\n\
           elseif story.var(2) == 4 then\n    story.set_var(1, 2)\n\
           else\n    while true do\n      story.set_var(1, 3)\n    end\n  end\n\
         end } }\n",
    )
    .unwrap();
    let block = file.section_block(0x51).unwrap();
    let second = needs(&path_conditions(block, &StmtPath::top(0).child(1, 0)));
    assert_eq!(
        second.writes,
        vec![
            Need::Trigger {
                number: 3,
                on: false
            },
            Need::Var {
                number: 2,
                value: 4
            },
        ]
    );
    let path = StmtPath::top(0).child(2, 0).child(0, 0);
    let otherwise = path_conditions(block, &path);
    assert_eq!(otherwise.len(), 2);
    assert!(path_conditions(block, &StmtPath::top(0)).is_empty());
}

#[test]
fn finds_what_reaches_a_spawn() {
    let file = StoryFile::parse(
        "local routines = {}\n\
         function routines.at_0010()\n\
           if story.trigger(1) then\n    return ENDED\n  end\n\
           if story.trigger(2) then\n    story.spawn_npc(5, 0, 0)\n    return ENDED\n\
           else\n    if not story.trigger(3) then\n      story.spawn_npc(5, 1, 0)\n\
           else\n      return routines.at_0020()\n    end\n  end\n\
         end\n\
         function routines.at_0020()\n\
           story.spawn_npc(6, 2, 0)\n\
         end\n\
         return { script = 0, sections = { [0x0000] = routines.at_0010 } }\n",
    )
    .unwrap();
    let block = file.section_block(0).unwrap();
    let spawns = |slot: i64| {
        move |stmt: &Stmt| match &stmt.kind {
            StmtKind::Call(call) => matches!(
                call.story_call_name(),
                Some(("spawn_npc", [_, number, _])) if number.as_number() == Some(slot)
            ),
            _ => false,
        }
    };
    let writes = |slot| needs(&conditions_to(&file, block, &spawns(slot)).unwrap()).writes;
    let trigger = |number, on| Need::Trigger { number, on };
    assert_eq!(writes(0), vec![trigger(1, false), trigger(2, true)]);
    assert_eq!(
        writes(2),
        vec![trigger(1, false), trigger(2, false), trigger(3, true)]
    );
    assert!(conditions_to(&file, block, &spawns(7)).is_none());
}
