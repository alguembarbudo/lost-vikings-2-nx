import tempfile
import unittest
from pathlib import Path

from tools.validate_entity_manifest import read_manifest, validate


class EntityManifestFormatTests(unittest.TestCase):
    def test_reads_legacy_five_field_rows_as_high_confidence(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "entities.txt"
            path.write_text("1\titem.rgba\t16\t16\titem\n", encoding="ascii")

            rows, errors = read_manifest(path)

            self.assertEqual(errors, [])
            self.assertEqual(rows[1]["role"], "item")
            self.assertEqual(rows[1]["confidence"], "high")

    def test_reads_current_six_field_rows_and_confidence(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "entities.txt"
            path.write_text(
                "2\tcrate.rgba\t32\t24\tblock\tlow\n"
                "3\tdoor.rgba\t16\t32\tdoor\thigh\n",
                encoding="ascii",
            )

            rows, errors = read_manifest(path)

            self.assertEqual(errors, [])
            self.assertEqual(rows[2]["confidence"], "low")
            self.assertEqual(rows[3]["confidence"], "high")

    def test_rejects_nonportable_and_traversal_sprite_paths(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "entities.txt"
            path.write_text(
                "1\t..\\evil.rgba\t8\t8\titem\thigh\n"
                "2\tC:\\temp\\evil.rgba\t8\t8\titem\thigh\n"
                "3\tC:/temp/evil.rgba\t8\t8\titem\thigh\n"
                "4\tparts/../../evil.rgba\t8\t8\titem\thigh\n"
                "5\tparts/valid.rgba\t8\t8\titem\thigh\n"
                "6\tparts/sprite.rgba:stream\t8\t8\titem\thigh\n"
                "7\tparts/NUL.rgba\t8\t8\titem\thigh\n"
                "8\tparts/invalid?.rgba\t8\t8\titem\thigh\n"
                "9\t.\t8\t8\titem\thigh\n",
                encoding="ascii",
            )

            rows, errors = read_manifest(path)

            self.assertEqual(set(rows), {5}, "unsafe paths must not reach asset lookup")
            unsafe = [error for error in errors if "unsafe sprite path" in error]
            self.assertEqual(len(unsafe), 8)
            self.assertFalse(any("valid.rgba" in error for error in errors))

    def test_validate_rejects_sprite_symlink_escape(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp) / "assets"
            entities = root / "entities"
            levels = root / "levels"
            entities.mkdir(parents=True)
            levels.mkdir()
            outside = Path(temp) / "outside.rgba"
            outside.write_bytes(bytes(4))
            try:
                (entities / "escape.rgba").symlink_to(outside)
            except (OSError, NotImplementedError):
                self.skipTest("file symlinks are unavailable on this runner")

            (entities / "entities.txt").write_text(
                "7\tescape.rgba\t1\t1\titem\n",
                encoding="ascii",
            )
            errors, missing, level_count, kind_count = validate(root)

            self.assertTrue(any("unsafe sprite path" in error for error in errors))
            self.assertEqual((missing, level_count, kind_count), ({}, 0, 0))


    def test_validate_rejects_manifest_and_directory_symlink_escapes(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp) / "assets"
            root.mkdir()
            outside = Path(temp) / "outside"
            outside.mkdir()
            (outside / "entities.txt").write_text(
                "7\titem.rgba\t1\t1\titem\n", encoding="ascii"
            )
            (outside / "item.rgba").write_bytes(bytes(4))

            try:
                (root / "entities").symlink_to(outside, target_is_directory=True)
            except (OSError, NotImplementedError):
                self.skipTest("directory symlinks are unavailable on this runner")

            errors, missing, level_count, kind_count = validate(root)
            self.assertTrue(any("escapes asset root" in error for error in errors))
            self.assertEqual((missing, level_count, kind_count), ({}, 0, 0))

            (root / "entities").unlink()
            entities = root / "entities"
            entities.mkdir()
            try:
                (entities / "entities.txt").symlink_to(outside / "entities.txt")
            except (OSError, NotImplementedError):
                self.skipTest("file symlinks are unavailable on this runner")

            errors, missing, level_count, kind_count = validate(root)
            self.assertTrue(any("manifest path escapes" in error for error in errors))
            self.assertEqual((missing, level_count, kind_count), ({}, 0, 0))


    def test_validate_rejects_level_file_symlink_escape(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp) / "assets"
            entities = root / "entities"
            levels = root / "levels"
            entities.mkdir(parents=True)
            levels.mkdir()
            (entities / "entities.txt").write_text("", encoding="ascii")
            outside = Path(temp) / "outside.lvm2"
            outside.write_bytes(b"not an LVM2 asset")
            try:
                (levels / "escape.lvm2").symlink_to(outside)
            except (OSError, NotImplementedError):
                self.skipTest("file symlinks are unavailable on this runner")

            errors, missing, level_count, kind_count = validate(root)

            self.assertTrue(any("unsafe level path" in error for error in errors))
            self.assertEqual((missing, level_count, kind_count), ({}, 1, 0))


    def test_rejects_unknown_confidence_and_field_count(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "entities.txt"
            path.write_text(
                "4\tthing.rgba\t8\t8\tother\tmedium\n"
                "5\ttoo\tfew\tfields\n",
                encoding="ascii",
            )

            _rows, errors = read_manifest(path)

            self.assertTrue(any("unknown confidence 'medium'" in error for error in errors))
            self.assertTrue(any("expected 5 legacy or 6 current" in error for error in errors))


if __name__ == "__main__":
    unittest.main()
