# core

What every module uses: `Result` and errors without exceptions, the log, the message templates, math, hashing, YAML
and the JSON schema checks, and the basic types. It depends only on `process_log`, the process's log; its only
third-party libraries are GLM and libyaml.
Documentation: [modules/engine/core](https://indie-modding-games.github.io/dw-engine/modules/engine/core).

## Public files

- `CoreAssert.hpp`: `DWE_ASSERT`, which stops the program when an invariant breaks, in every build
- `CoreBytes.hpp`: `littleEndianAt` and `storeLittleEndian`, an unsigned integer read from or written to bytes
- `CoreEffectOpcodes.hpp`: the opcodes of the effect scripts, shared by the extractor and the battle
- `CoreCollisionTriggers.hpp`: the collision values of a map cell that make the player's cell do something
- `CoreError.hpp`: `Error` and `Result<T>`, the way a recoverable failure travels
- `CoreGenerationalKey.hpp`: `GenerationalKey`, a slot and its generation, which tells a live value from an earlier one in a reused slot
- `CoreLog.hpp`: `logInfo` and its siblings, over the process's log (`platform/process_log`)
- `CoreMath.hpp`: vectors, matrices and quaternions, with GLM configured once
- `CoreMessage.hpp`: `formatMessage`, which fills a named message template
- `CoreMessages.hpp`: the message templates of this package
- `CoreNumberText.hpp`: `fromChars` the same on every platform, and `wholeNumber`, the number a whole text spells
- `CoreOriginalMath.hpp`: the original's integer trigonometry, for what must land on its numbers
- `CoreParallel.hpp`: `runInParallel`, which spreads the indices of a job over the machine's threads
- `CoreSha1.hpp`: an incremental SHA-1 digest
- `CoreStoryModules.hpp`: the version of the story modules, shared by the extractor and the game
- `CoreWords.hpp`: `wordsOf`, the space-separated words of a text
- `CoreYaml.hpp`: `YamlNode`, `parseYaml` and `emitYaml`
- `FixedStep.hpp`: splits real time into fixed logic ticks
- `JsonSchema.hpp`: compiles a JSON Schema and checks YAML documents against it
- `LogRing.hpp`: the last lines of the log, kept in memory for a bug report

## Diagram

```mermaid
graph LR
  Modules -->|logInfo, DWE_ASSERT| CoreLog
  Modules -->|Result, Error| CoreError
  Loaders --> CoreYaml --> libyaml
  Loaders --> JsonSchema --> SchemaPattern
  JsonSchema --> CoreYaml
  CoreLog --> LogRing
```

## Build

```sh
packages/tooling/dev.sh build --filter core
packages/tooling/dev.sh test --filter core       # its tests (ctest label core)
packages/tooling/dev.sh test --filter ...core    # and those of everything that depends on it
```
