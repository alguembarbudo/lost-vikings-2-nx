#!/usr/bin/env python3
import tempfile
import unittest
from pathlib import Path

from tools.check_reproducible_assets import compare_trees, hash_tree


class ReproducibleAssetTests(unittest.TestCase):
    def test_hash_tree_is_stable_for_identical_trees(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            first = root / "first"
            second = root / "second"
            (first / "nested").mkdir(parents=True)
            (second / "nested").mkdir(parents=True)
            (first / "nested" / "asset.bin").write_bytes(b"same bytes")
            (second / "nested" / "asset.bin").write_bytes(b"same bytes")
            self.assertEqual(hash_tree(first), hash_tree(second))
            self.assertEqual(compare_trees(first, second, "fixture"), [])

    def test_compare_trees_reports_changed_file(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            first = root / "first"
            second = root / "second"
            first.mkdir()
            second.mkdir()
            (first / "asset.bin").write_bytes(b"first")
            (second / "asset.bin").write_bytes(b"second")
            self.assertEqual(
                compare_trees(first, second, "fixture"),
                ["fixture: content differs: asset.bin"],
            )

    def test_compare_trees_reports_missing_file(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            first = root / "first"
            second = root / "second"
            first.mkdir()
            second.mkdir()
            (first / "only-first.bin").write_bytes(b"data")
            self.assertEqual(
                compare_trees(first, second, "fixture"),
                ["fixture: only in first run: only-first.bin"],
            )


if __name__ == "__main__":
    unittest.main()
