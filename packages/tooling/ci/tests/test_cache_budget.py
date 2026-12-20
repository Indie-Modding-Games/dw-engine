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


# One cache of each kind that keeps its space free while missing, 500 MB each (3 GB): none is
# missing, so nothing is kept free.
PROTECTED = [cache(prefix + "a", 500 * MB, 10) for prefix, _, size in cache_budget.TIERS if size]


def keys(caches: list[dict]) -> list[str]:
    return [c["key"] for c in caches]


class PlanTest(unittest.TestCase):
    def test_mac_goes_before_the_unknown_caches(self) -> None:
        mac = [cache("vcpkg-release-darwin-aarch64-a", 1300 * MB, 99), cache("ccache-release-darwin-aarch64-1", 500 * MB, 99)]
        kept, dropped = cache_budget.plan(PROTECTED + mac + [cache("unknown-a", 3 * GB, 99)])
        self.assertEqual(keys(kept), keys(PROTECTED) + keys(mac))
        self.assertEqual(keys(dropped), ["unknown-a"])

    def test_a_missing_checks_cache_keeps_its_space_free(self) -> None:
        present = [c for c in PROTECTED if not c["key"].startswith("vcpkg-ci-linux-x86_64-")]
        mac = cache("vcpkg-release-darwin-x86_64-a", 3500 * MB)
        _, dropped = cache_budget.plan(present + [mac])
        self.assertEqual(keys(dropped), [mac["key"]])
        # With it present, the same Mac cache fits.
        _, dropped = cache_budget.plan(PROTECTED + [mac])
        self.assertEqual(dropped, [])

    def test_mac_fills_only_the_shared_budget(self) -> None:
        mac = cache("vcpkg-release-darwin-aarch64-llvm22-a", 4200 * MB)
        _, dropped = cache_budget.plan(PROTECTED + [mac])
        self.assertEqual(keys(dropped), [mac["key"]])
        cross = cache("macos-cross-a", 4200 * MB)
        _, dropped = cache_budget.plan(PROTECTED + [cross])
        self.assertEqual(dropped, [])

    def test_within_a_tier_the_most_recently_used_stay(self) -> None:
        old = cache("macos-cross-1", 3500 * MB, accessed=1, ref="refs/pull/1/merge")
        new = cache("macos-cross-2", 3500 * MB, accessed=2, ref="refs/pull/2/merge")
        _, dropped = cache_budget.plan(PROTECTED + [old, new])
        self.assertEqual(keys(dropped), [old["key"]])

    def test_tiers(self) -> None:
        self.assertEqual(cache_budget.tier_of("vcpkg-ci-linux-x86_64-123"), 0)
        self.assertEqual(cache_budget.tier_of("ccache-release-linux-x86_64-527"), 1)
        self.assertEqual(cache_budget.tier_of("ccache-release-darwin-abc"), 4)
        self.assertEqual(cache_budget.tier_of("ccache-android-abc"), cache_budget.OTHER_TIER)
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
        mac = cache("vcpkg-release-darwin-aarch64-a", 4000 * MB)
        fits, deleted = self.room(PROTECTED + [mac], "macos-cross-7", "macos-cross-", ref=PR)
        self.assertTrue(fits)
        self.assertEqual(deleted, [mac["key"]])

    def test_what_does_not_fit_deletes_nothing(self) -> None:
        cross = cache("macos-cross-a", 4000 * MB)
        fits, deleted = self.room(PROTECTED + [cross], "vcpkg-release-darwin-aarch64-b", "vcpkg-release-darwin-aarch64-")
        self.assertFalse(fits)
        self.assertEqual(deleted, [])

    def test_the_older_copy_does_not_count_and_gives_the_size(self) -> None:
        cross = cache("macos-cross-a", 6100 * MB)
        fits, deleted = self.room(PROTECTED + [cross], "vcpkg-ci-linux-x86_64-2", "vcpkg-ci-linux-x86_64-")
        self.assertTrue(fits)
        self.assertEqual(deleted, [])
        # Main's copy is not a pull request's older copy: it counts, and the cross tools go.
        fits, deleted = self.room(PROTECTED + [cross], "vcpkg-ci-linux-x86_64-2", "vcpkg-ci-linux-x86_64-", ref=PR)
        self.assertTrue(fits)
        self.assertEqual(deleted, [cross["key"]])

    def test_a_failed_deletion_does_not_save(self) -> None:
        mac = cache("vcpkg-release-darwin-aarch64-a", 4000 * MB)
        fits, _ = self.room(PROTECTED + [mac], "macos-cross-7", "macos-cross-", ref=PR,
                            deletes=False)
        self.assertFalse(fits)


if __name__ == "__main__":
    unittest.main()
