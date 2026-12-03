"""The oracle on the saved captures of the original and their dwe traces (local gate only: captures stay out of git).

DWE_ORACLE_TRACES names the folder of the pairs <name>-orig.jsonl and <name>-dwe.jsonl. Without it the run exits 77,
which ctest shows as skipped. oracle/saved_traces.json holds what the comparison of each pair finds today: the fields
that diverge and when they first do. A change there is a change in dwe or in the oracle, to look at and record.
"""

from __future__ import annotations

import json
import os
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import oracle_compare  # noqa: E402

SKIPPED_RUN_EXIT_CODE = 77
EXPECTED = Path(__file__).resolve().parent / "oracle" / "saved_traces.json"
TRACES = os.environ.get("DWE_ORACLE_TRACES")


class SavedTracesTests(unittest.TestCase):
    def test_each_saved_pair_diverges_where_it_did(self):
        for pair in json.loads(EXPECTED.read_text()):
            with self.subTest(pair=pair["name"]):
                folder = Path(TRACES)
                reference = oracle_compare.load(folder / f"{pair['name']}-orig.jsonl")[1]
                dwe = oracle_compare.load(folder / f"{pair['name']}-dwe.jsonl")[1]
                report = oracle_compare.compare(reference, dwe, pair["align"], dict(oracle_compare.DEFAULT_TOLERANCE),
                                                float(pair["max_seconds"]))
                found = {f["field"]: f["first_divergence"]["t"] for f in report["fields"] if f["first_divergence"]}
                self.assertEqual(report["compared_seconds"], pair["compared_seconds"])
                self.assertEqual(found, pair["first_divergences"])


if __name__ == "__main__":
    if not TRACES:
        print("DWE_ORACLE_TRACES is not set: skipping the oracle on the saved captures")
        sys.exit(SKIPPED_RUN_EXIT_CODE)
    unittest.main()
