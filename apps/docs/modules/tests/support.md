# Test support

What the tests of all modules share, linked with `dwe_test_main`.

`<TestSupportUserAssets.hpp>` is the only place that reads the variables holding the user's own assets that
`packages/tooling/dev.sh` mounts read-only: `userDisc()` (`DWE_DISC`, the disc image), `userContent()`
(`DWE_CONTENT`, a folder extracted with `dwx`) and `userDecomp()` (`DWE_DECOMP`, a copy of the decomp). CI has
none of them: a test that needs them is skipped when they are missing and its name starts with "the user's disc" so it runs as a
slow test.

`<TempFolder.hpp>` is `TempFolder`, a folder with a unique name under the system temporary folder
that is deleted with everything in it at the end of the test. The game and the tools do not read these variables: in development they use `--dev-assets`
([development assets](../../architecture/development-assets.md)).

`<TestSupportZipWriter.hpp>` writes `.zip` archives in tests (`zipArchive`, `writeZip`, `zipFilesOf` for
a whole folder), with headers that can be forged (method, declared size, encryption, link attributes) to
test the rejections of the `content` reader.

`<TestSupportScriptWarpFixtures.hpp>` is the `field/script_warps` of a synthetic script with a recursion: the
`formats` tests check that extraction produces it and the `field` ones that the field takes that warp and registers it
once.

`SignalReplay.hpp` (target `dwe_signal_replay`) plays a transcript of the signaling server back to the game's client.
[dw-signal](https://github.com/Indie-Modding-Games/dw-signal)'s `test/lobby.test.ts` records the transcript (`packages/testing/support/signal/lobby-transcript.json`:
a co-op lobby of four, every socket's opening, messages and closing, with the room's code and token as placeholders)
from the real server code and fails when the server no longer says it; `DWE_UPDATE_TRANSCRIPT=1` writes it again after a
deliberate protocol change. The game's side replays it: each socket the client opens takes the transcript's next one and
must open its URL and say what the transcript's client said (`packages/engine/net/tests/SignalLobbyContractTests.cpp`
for the signaling client, the public list, `/v1/info` and the room's notices; `apps/game/tests/OnlineLobbyContractTests.cpp`
for the room list as the screens show it). ctest runs the Node side too when Node 22.18 or later is installed.

`StandInBasePacks.hpp` and `ExtractedContentPacks.hpp` (target `dwe_test_packs`) mount packs for a test.
`StandInBasePacks` puts a pack folder (the game pack, `DWE_GAME_PACK`) over a base pack whose original tables are empty,
so the game pack's rules and data load with no disc; `ExtractedContentPacks::open()` mounts the content `DWE_CONTENT`
names, or gives nothing and skips the case when it is not set. Both mount through `TestPackMount.hpp`.
