import sys
import tempfile
import unittest
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from prepare_hybrid_opening_assets import LAYERS, KEY, prepare_assets


class PrepareHybridOpeningAssetsTests(unittest.TestCase):
    def make_inputs(self, folder: Path) -> None:
        for name in LAYERS:
            size = (6, 3 * 8) if name == "flag_strip" else (8, 4)
            image = Image.new("RGBA", size, (30, 60, 90, 255))
            if name != "sky":
                image.putpixel((0, 0), (10, 20, 30, 0))
            image.save(folder / f"{name}.png")

    def test_writes_seven_color_key_bmps_at_requested_size(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "source"
            output = root / "output"
            source.mkdir()
            self.make_inputs(source)

            seam = prepare_assets(source, output, width=16, height=8)

            self.assertGreaterEqual(seam, 0)
            self.assertLess(seam, 16)
            self.assertEqual(sorted(p.name for p in output.glob("*.bmp")),
                             sorted(f"{name}.bmp" for name in LAYERS))
            for name in LAYERS:
                with Image.open(output / f"{name}.bmp") as result:
                    expected_size = (6, 3 * 8) if name == "flag_strip" else (16, 8)
                    self.assertEqual(result.size, expected_size)
                    rgb = result.convert("RGB")
                    if name != "sky":
                        self.assertIn(KEY, set(rgb.getdata()))
                    self.assertEqual(rgb.getpixel((4, 4)), (30, 60, 90))


    def test_ocean_and_foam_use_a_shared_seamless_loop_origin(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "source"
            output = root / "output"
            source.mkdir()
            self.make_inputs(source)

            # A duplicated column boundary gives the seam selector a clear,
            # exact low-discontinuity origin for both water layers.
            for name in ("ocean", "foam"):
                image = Image.new("RGBA", (8, 4), (0, 0, 0, 255))
                columns = [(10, 20, 30), (20, 30, 40), (30, 40, 50),
                           (30, 40, 50), (50, 60, 70), (60, 70, 80),
                           (70, 80, 90), (80, 90, 100)]
                for x, color in enumerate(columns):
                    for y in range(4):
                        image.putpixel((x, y), (*color, 255))
                image.save(source / f"{name}.png")

            seam = prepare_assets(source, output, width=8, height=4)
            self.assertEqual(seam, 3)

            for name in ("ocean", "foam"):
                with Image.open(output / f"{name}.bmp") as result:
                    rgb = result.convert("RGB")
                    self.assertEqual(rgb.getpixel((0, 2)), rgb.getpixel((7, 2)))


    def test_rejects_flag_strip_frames_above_texture_budget(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            self.make_inputs(root)
            Image.new("RGBA", (513, 8 * 257), (30, 60, 90, 255)).save(
                root / "flag_strip.png"
            )
            with self.assertRaisesRegex(ValueError, "at most 512x256"):
                prepare_assets(root, root / "output", width=8, height=4)

    def test_rejects_partial_alpha(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            self.make_inputs(root)
            image = Image.open(root / "ship.png").convert("RGBA")
            image.putpixel((2, 1), (10, 20, 30, 128))
            image.save(root / "ship.png")
            with self.assertRaisesRegex(ValueError, "partial alpha"):
                prepare_assets(root, root / "output", width=8, height=4)

    def test_rejects_reserved_key_collision(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            self.make_inputs(root)
            image = Image.open(root / "ocean.png").convert("RGBA")
            image.putpixel((3, 2), (*KEY, 255))
            image.save(root / "ocean.png")
            with self.assertRaisesRegex(ValueError, "collides with reserved key"):
                prepare_assets(root, root / "output", width=8, height=4)


if __name__ == "__main__":
    unittest.main()
