# ui_answers

What a UI backend without Lua gets from the contract's queries and actions (`services` layer, target
`dwe::ui_answers`): the UI API's own scripts (`ui/api/*.lua` of the game pack), the ones the classic UI's documents run,
in a script VM of the host's. The app hands `scriptAnswers` to the UI in `UiDesc::answers`, and the VM starts the first
time a backend asks for something. Read
[answers for a backend](https://docs.project-folder.com/architecture/modules#ui-answers).

## Public files

- `ScriptAnswers.hpp`: makes the answers over the game's packs, texts, settings and commands

## Diagram

```mermaid
graph LR
  Backend[UI backend] -->|query, action| Host[ui: AnswerDesk] --> ScriptAnswers
  ScriptAnswers --> Scripts[ui/api/*.lua in a ScriptVm]
  Scripts --> AnswerReader -->|rows| Host
```

Build and test only this package: `packages/tooling/dev.sh test --filter ui_answers`. The game's
`UiHostAnswersTests.cpp` compares every query with what the documents' Lua gets.
