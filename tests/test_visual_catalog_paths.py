import json
import tempfile
import unittest
from pathlib import Path

from tools.visual_catalog import safe_asset_path, snes_catalog


class VisualCatalogPathTests(unittest.TestCase):
    def test_rejects_absolute_traversal_and_windows_only_paths(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp) / "assets"
            root.mkdir()
            for value in (
                "",
                ".",
                "../outside.bin",
                "nested/../../outside.bin",
                "/tmp/outside.bin",
                r"..\outside.bin",
                r"C:\temp\outside.bin",
                "C:/temp/outside.bin",
                r"\\server\share\outside.bin",
                "sprite.rgba:stream",
                "NUL.rgba",
                "bad?.rgba",
                "trailing.rgba.",
            ):
                with self.subTest(value=value):
                    with self.assertRaises(ValueError):
                        safe_asset_path(root, value)

    def test_accepts_nested_relative_path_and_rejects_symlink_escape(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp) / "assets"
            nested = root / "levels" / "world"
            nested.mkdir(parents=True)
            self.assertEqual(
                Path(safe_asset_path(root, "levels/world/level.lvm2")),
                (nested / "level.lvm2").resolve(),
            )

            outside = Path(temp) / "outside"
            outside.mkdir()
            try:
                (root / "escape").symlink_to(outside, target_is_directory=True)
            except (OSError, NotImplementedError):
                self.skipTest("directory symlinks are unavailable on this runner")

            with self.assertRaises(ValueError):
                safe_asset_path(root, "escape/secret.lvm2")

    def test_level_index_directory_cannot_escape_snes_root(self):
        with tempfile.TemporaryDirectory() as temp:
            snes = Path(temp) / "snes"
            levels = snes / "levels"
            levels.mkdir(parents=True)
            outside = Path(temp) / "outside"
            outside.mkdir()
            (outside / "preview.png").write_bytes(
                b"\x89PNG\r\n\x1a\n" + bytes(16)
            )
            (levels / "index.json").write_text(
                json.dumps({"levels": [{"index": 1, "dir": "../../outside"}]}),
                encoding="utf-8",
            )

            with self.assertRaises(ValueError):
                snes_catalog(str(snes), str(Path(temp) / "engine"))

    def test_hud_and_ui_manifests_cannot_escape_engine_subdirectories(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            snes = root / "snes"
            snes.mkdir()
            engine = root / "engine"

            hud = engine / "hud"
            hud.mkdir(parents=True)
            (hud / "hud.txt").write_text(
                "border 1 1 ../../outside.rgba\n", encoding="utf-8"
            )
            with self.assertRaises(ValueError):
                snes_catalog(str(snes), str(engine))

            (hud / "hud.txt").unlink()
            ui = engine / "ui"
            ui.mkdir()
            (ui / "ui.txt").write_text(
                "menu\t../../outside.rgba\t1\t1\n", encoding="utf-8"
            )
            with self.assertRaises(ValueError):
                snes_catalog(str(snes), str(engine))


if __name__ == "__main__":
    unittest.main()
