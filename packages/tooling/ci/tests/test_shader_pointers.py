"""No shader indexes structs through a buffer address: Intel's Windows driver crashes building such a pipeline."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[4]
STRUCT = re.compile(r"\bstruct\s+(\w+)")
# ((Light*)push.lights)[index], or a pointer variable of that type indexed later.
INDEXED_CAST = re.compile(r"\(\(\s*(\w+)\s*\*\s*\)[^;\[\]]*\)\s*\[")
POINTER = re.compile(r"\b(\w+)\s*\*\s*(\w+)\s*=")


def struct_reads(source: str) -> list[str]:
    structs = set(STRUCT.findall(source))
    found = [name for name in INDEXED_CAST.findall(source) if name in structs]
    for name, variable in POINTER.findall(source):
        if name in structs and re.search(rf"\b{variable}\s*\[", source):
            found.append(name)
    return found


class ShaderPointers(unittest.TestCase):
    def test_finds_an_indexed_struct(self):
        light = "struct Light { float4 color; };\n"
        self.assertEqual(struct_reads(light + "Light a = ((Light*)push.lights)[i];"), ["Light"])
        self.assertEqual(struct_reads(light + "Light* all = (Light*)push.lights; use(all[i]);"), ["Light"])
        self.assertEqual(struct_reads(light + "float4* all = (float4*)push.lights; use(all[i]);"), [])

    def test_the_shaders(self):
        shaders = [path for folder in ("apps", "packages") for path in (ROOT / folder).rglob("*.slang")]
        self.assertGreater(len(shaders), 10)
        for path in shaders:
            with self.subTest(shader=str(path.relative_to(ROOT))):
                self.assertEqual(struct_reads(path.read_text(encoding="utf-8")), [])


if __name__ == "__main__":
    unittest.main()
