"""The network schema's generator (packages/tooling/codegen/netplay.py) and its YAML reader."""

from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import netplay  # noqa: E402
import netplay_codec  # noqa: E402
import netplay_cpp  # noqa: E402
import netplay_records  # noqa: E402
import netplay_samples  # noqa: E402
import schema_yaml  # noqa: E402
from netplay_schema import SchemaError, load  # noqa: E402

ROOT = Path(__file__).resolve().parents[4]

SCHEMA = """# A bird's protocol.
schema: 1
protocols:
  - protocol: bird
    namespace: dwe::bird
    header: BirdMessages
    describe: bird
    firstKind: "0x20"
    lastKind: "0x21"
    version: 2
    history: >
      1: songs (#12,
      #13). 2: nests.
    constants:
      - MaxSongs: std::size_t 4
        doc: A bird knows this many.
    aliases:
      - BirdId: u8 player
    enums:
      - enum: Mood
        values: [Calm, Loud]
    structs:
      - struct: Song
        fields:
          notes: list<u8> items=MaxSongs nonempty
      - struct: Sing
        kind: "0x20"
        datagram: true
        fields:
          bird: BirdId
          mood: Mood
          songs: list<Song> items=MaxSongs
          nest: u32 since=2
        samples:
          bird: 1
      - struct: Nest
        kind: "0x21"
        trim: true
        fields:
          x: i32 coord
          owner: optional<BirdId> none=0xFF
          key: u64 since=2
    messages: [Sing, Nest]
records:
  - record: Tree
    doc: A tree in the list.
    fields:
      name: string
      height: number
      kind: string oak|pine named=TreeKind
"""


def write_schema(folder: Path, text: str = SCHEMA) -> Path:
    path = folder / "netplay.yaml"
    path.write_text(text, encoding="utf-8")
    return path


class SchemaYamlTests(unittest.TestCase):
    def test_folded_text_keeps_hashes_and_comments_go(self) -> None:
        document = schema_yaml.parse(SCHEMA, Path("bird.yaml"))
        self.assertEqual(document["protocols"][0]["history"], "1: songs (#12, #13). 2: nests.")
        self.assertEqual(document["protocols"][0]["messages"], ["Sing", "Nest"])

    def test_a_key_set_twice_fails(self) -> None:
        with self.assertRaisesRegex(schema_yaml.SchemaYamlError, "set twice"):
            schema_yaml.parse("a: 1\na: 2\n", Path("x.yaml"))


class SchemaTests(unittest.TestCase):
    def load(self, text: str = SCHEMA):
        with tempfile.TemporaryDirectory() as folder:
            return load(write_schema(Path(folder), text))

    def test_reads_protocols_and_records(self) -> None:
        schema = self.load()
        bird = schema.protocols["bird"]
        self.assertEqual([s.name for s in bird.message_structs()], ["Sing", "Nest"])
        self.assertEqual(bird.structs["Sing"].kind_name, "SingKind")
        self.assertEqual(schema.records[0].fields[2].named, "TreeKind")

    def test_unknown_attributes_and_types_fail(self) -> None:
        with self.assertRaisesRegex(SchemaError, "unknown attribute"):
            self.load(SCHEMA.replace("x: i32 coord", "x: i32 round"))
        with self.assertRaisesRegex(SchemaError, "unknown type"):
            self.load(SCHEMA.replace("mood: Mood", "mood: Feeling"))

    def test_a_message_needs_a_kind(self) -> None:
        with self.assertRaisesRegex(SchemaError, "not a struct with a kind"):
            self.load(SCHEMA.replace("messages: [Sing, Nest]", "messages: [Sing, Nest, Song]"))

    def test_the_game_schema_holds_every_message(self) -> None:
        schema = load(ROOT / "packages/protocol/netplay.yaml")
        self.assertEqual(len(schema.protocols["coop"].messages), 62)
        self.assertEqual(len(schema.protocols["versus"].messages), 5)


class GeneratorTests(unittest.TestCase):
    def setUp(self) -> None:
        self.folder = tempfile.TemporaryDirectory()
        self.schema = load(write_schema(Path(self.folder.name)))
        self.bird = self.schema.protocols["bird"]

    def tearDown(self) -> None:
        self.folder.cleanup()

    def test_header_declares_types_in_order(self) -> None:
        header = netplay_cpp.header(self.bird)
        self.assertIn("inline constexpr std::uint32_t ProtocolVersion = 2;", header)
        self.assertLess(header.index("struct Song {"), header.index("struct Sing {"))
        self.assertIn("using Message = std::variant<Sing, Nest>;", header)
        self.assertIn("inline constexpr std::uint8_t NestKind = 0x21;", header)
        self.assertIn("static constexpr bool datagram = true;", header)

    def test_codec_checks_reads_tails_and_datagrams(self) -> None:
        codec = netplay_codec.source(self.bird, "BirdProtocol.hpp")
        self.assertIn("validPlayer(v.bird)", codec)
        self.assertIn("validCoordinate(v.x)", codec)
        self.assertIn("const Nest defaults{};", codec)
        self.assertIn("in.ok() && !in.done()", codec)
        self.assertIn("exceeds the unreliable datagram limit", codec)
        self.assertIn('"invalid bird nest"', codec)

    def test_samples_take_the_schema_values(self) -> None:
        source = netplay_samples.source(self.bird, "BirdMessagesSamples.hpp")
        self.assertIn(".bird = 1", source)
        self.assertIn("Message{Nest{", source)

    def test_records_in_cpp_and_typescript(self) -> None:
        cpp = netplay_records.cpp_header(self.schema.records, "dwe::net")
        self.assertIn("double height = 0.0;", cpp)
        self.assertIn('visit("kind", record.kind);', cpp)
        ts = netplay_records.typescript(self.schema.records)
        self.assertIn('export type TreeKind = "oak" | "pine";', ts)
        self.assertIn("  kind: TreeKind;", ts)

    def test_cli_writes_and_checks(self) -> None:
        folder = Path(self.folder.name)
        schema = folder / "netplay.yaml"
        self.assertEqual(netplay.main(["cpp", "--schema", str(schema), "--protocol", "bird", "--out", str(folder)]), 0)
        self.assertTrue((folder / "BirdMessagesCodec.cpp").exists())
        out = folder / "tree.ts"
        self.assertEqual(netplay.main(["ts", "--schema", str(schema), "--out", str(out), "--check"]), 1)
        self.assertEqual(netplay.main(["ts", "--schema", str(schema), "--out", str(out)]), 0)
        self.assertEqual(netplay.main(["ts", "--schema", str(schema), "--out", str(out), "--check"]), 0)


if __name__ == "__main__":
    unittest.main()
