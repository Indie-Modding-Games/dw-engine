"""Tests of the Actions cache budget (packages/tooling/ci/cache_budget.py)."""

from __future__ import annotations

import sys
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import cache_budget  # noqa: E402
from cache_budget import GB, MAIN, MB  # noqa: E402

PR = "refs/pull/7/merge"


def cache(key: str, size: int, accessed: float = 0, ref: str = MAIN, cache_id: int = 0) -> dict:
    return {"id": cache_id or hash(key), "key": key, "ref": ref, "size": size, "accessed": accessed,
            "tier": cache_budget.tier_of(key)}


# One cache of each kind that keeps its space free while missing, 500 MB each (4.5 GB): none is
# missing, so nothing is kept free.
PROTECTED = [cache(prefix + "a", 500 * MB, 10) for prefix, _, size in cache_budget.TIERS if size]


def keys(caches: list[dict]) -> list[str]:
    return [c["key"] for c in caches]


class PlanTest(unittest.TestCase):
    def test_android_goes_before_the_checks_caches(self) -> None:
        android = [cache("vcpkg-android-arm64-v8a-a", 1300 * MB, 99), cache("ccache-android-arm64-v8a-1", 500 * MB, 99)]
        kept, dropped = cache_budget.plan(PROTECTED + android + [cache("unknown-a", 3 * GB, 99)])
        self.assertEqual(keys(kept), keys(PROTECTED) + keys(android))
        self.assertEqual(keys(dropped), ["unknown-a"])

    def test_a_missing_checks_cache_keeps_its_space_free(self) -> None:
        present = [c for c in PROTECTED if not c["key"].startswith("ccache-ci-linux-")]
        android = cache("vcpkg-android-x86_64-a", 2500 * MB)
        _, dropped = cache_budget.plan(present + [android])
        self.assertEqual(keys(dropped), [android["key"]])
        # With it present, the same Android cache fits.
        _, dropped = cache_budget.plan(PROTECTED + [android])
        self.assertEqual(dropped, [])

    def test_mac_and_android_fill_only_the_shared_budget(self) -> None:
        mac = cache("vcpkg-release-darwin-aarch64-llvm22-a", 2700 * MB)
        _, dropped = cache_budget.plan(PROTECTED + [mac])
        self.assertEqual(keys(dropped), [mac["key"]])
        launcher = cache("launcher-linux-a", 2700 * MB)
        _, dropped = cache_budget.plan(PROTECTED + [launcher])
        self.assertEqual(dropped, [])

    def test_within_a_tier_the_most_recently_used_stay(self) -> None:
        old = cache("ccache-pr-ci-linux-1-1-1", 2400 * MB, accessed=1, ref="refs/pull/1/merge")
        new = cache("ccache-pr-ci-linux-2-1-1", 2400 * MB, accessed=2, ref="refs/pull/2/merge")
        _, dropped = cache_budget.plan(PROTECTED + [old, new])
        self.assertEqual(keys(dropped), [old["key"]])

    def test_tiers(self) -> None:
        self.assertEqual(cache_budget.tier_of("ccache-ci-linux-123"), 0)
        self.assertEqual(cache_budget.tier_of("ccache-pr-ci-linux-527-1-1"), 2)
        self.assertEqual(cache_budget.tier_of("gradle-android-abc"), 5)
        self.assertEqual(cache_budget.tier_of("setup-java-Linux-x64-gradle-a"), cache_budget.OTHER_TIER)


class RoomTest(unittest.TestCase):
    def room(self, caches: list[dict], key: str, prefix: str, ref: str = MAIN,
             deletes: bool = True) -> tuple[bool, list[str]]:
        deleted: list[str] = []

        def delete(c: dict) -> bool:
            deleted.append(c["key"])
            return deletes

        # A new cache without an older copy is measured on disk: 200 MB.
        with mock.patch.object(cache_budget, "list_caches", return_value=caches), \
                mock.patch.object(cache_budget, "delete", side_effect=delete), \
                mock.patch.object(cache_budget, "size_on_disk", return_value=200 * MB), \
                mock.patch.dict("os.environ", {"GITHUB_REF": ref}):
            return cache_budget.room(key, prefix, []), deleted

    def test_room_is_made_by_deleting_what_matters_less(self) -> None:
        android = cache("vcpkg-android-host-a", 2600 * MB)
        fits, deleted = self.room(PROTECTED + [android], "ccache-pr-ci-linux-7-1-1", "ccache-pr-ci-linux-7-", ref=PR)
        self.assertTrue(fits)
        self.assertEqual(deleted, [android["key"]])

    def test_what_does_not_fit_deletes_nothing(self) -> None:
        launcher = cache("launcher-linux-a", 2600 * MB)
        fits, deleted = self.room(PROTECTED + [launcher], "vcpkg-android-arm64-v8a-b", "vcpkg-android-arm64-v8a-")
        self.assertFalse(fits)
        self.assertEqual(deleted, [])

    def test_the_older_copy_does_not_count_and_gives_the_size(self) -> None:
        launcher = cache("launcher-linux-a", 4600 * MB)
        fits, deleted = self.room(PROTECTED + [launcher], "ccache-ci-linux-2", "ccache-ci-linux-")
        self.assertTrue(fits)
        self.assertEqual(deleted, [])
        # Main's copy is not a pull request's older copy: it counts, and the launcher's goes.
        fits, deleted = self.room(PROTECTED + [launcher], "ccache-ci-linux-2", "ccache-ci-linux-", ref=PR)
        self.assertTrue(fits)
        self.assertEqual(deleted, [launcher["key"]])

    def test_a_failed_deletion_does_not_save(self) -> None:
        android = cache("vcpkg-android-host-a", 2600 * MB)
        fits, _ = self.room(PROTECTED + [android], "ccache-pr-ci-linux-7-1-1", "ccache-pr-ci-linux-7-", ref=PR,
                            deletes=False)
        self.assertFalse(fits)


if __name__ == "__main__":
    unittest.main()
