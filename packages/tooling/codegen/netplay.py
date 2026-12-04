"""Generate the network messages from packages/protocol/netplay.yaml.

`cpp --protocol NAME --out DIR` writes the protocol's declarations (<header>.hpp), its codec (<header>Codec.cpp)
and the samples its tests round-trip (<header>Samples.hpp/.cpp). `records --out FILE` writes the C++ room list
records and `ts --out FILE` the TypeScript ones the signaling server builds; `--check` only checks that FILE is up
to date.
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

import netplay_codec
import netplay_cpp
import netplay_records
import netplay_samples
import schema_yaml
from netplay_schema import SchemaError, load

ROOT = Path(__file__).resolve().parents[3]


def write_if_changed(path: Path, text: str) -> None:
    if not path.exists() or path.read_text(encoding="utf-8") != text:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8", newline="\n")


def protocol_files(schema, name: str) -> dict[str, str]:
    if name not in schema.protocols:
        raise SchemaError(f"no protocol {name!r} in the schema")
    protocol = schema.protocols[name]
    public = protocol.header.removesuffix("Messages") + "Protocol.hpp"
    samples = f"{protocol.header}Samples.hpp"
    return {
        f"{protocol.header}.hpp": netplay_cpp.header(protocol),
        f"{protocol.header}Codec.cpp": netplay_codec.source(protocol, public),
        samples: netplay_samples.header(protocol, public),
        f"{protocol.header}Samples.cpp": netplay_samples.source(protocol, samples),
    }


def check_or_write(path: Path, text: str, check: bool, target: str) -> int:
    if not check:
        write_if_changed(path, text)
        return 0
    if path.exists() and path.read_text(encoding="utf-8") == text:
        return 0
    print(f"{path} is not the one netplay.yaml generates; run python3 packages/tooling/codegen/netplay.py {target}",
          file=sys.stderr)
    return 1


def run(arguments: argparse.Namespace) -> int:
    schema = load(arguments.schema)
    if arguments.target == "cpp":
        for name, text in protocol_files(schema, arguments.protocol).items():
            write_if_changed(arguments.out / name, text)
        return 0
    if arguments.target == "records":
        text = netplay_records.cpp_header(schema.records, arguments.namespace)
        return check_or_write(arguments.out, text, arguments.check, "records")
    out = arguments.out or ROOT / "apps/versus-signal/src/generated/netplay.ts"
    return check_or_write(out, netplay_records.typescript(schema.records), arguments.check, "ts")


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("target", choices=("cpp", "records", "ts"))
    parser.add_argument("--schema", type=Path, default=ROOT / "packages/protocol/netplay.yaml")
    parser.add_argument("--protocol", default="coop", help="the protocol whose C++ files to write")
    parser.add_argument("--namespace", default="dwe::net", help="the namespace of the C++ records")
    parser.add_argument("--out", type=Path, help="the folder of the C++ files, or the records file")
    parser.add_argument("--check", action="store_true", help="only check that the file is up to date")
    arguments = parser.parse_args(argv)
    if arguments.out is None and arguments.target != "ts":
        parser.error(f"{arguments.target} needs --out")
    try:
        return run(arguments)
    except (schema_yaml.SchemaYamlError, SchemaError) as error:
        print(f"netplay: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
