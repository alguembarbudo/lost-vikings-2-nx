import tempfile
import unittest
from pathlib import Path

from PIL import Image

from tools.compare_widescreen import compare


class CompareWidescreenTests(unittest.TestCase):
    def test_creates_visual_outputs_and_report(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            original = Image.new("RGB", (8, 4), (0, 0, 0))
            wide = Image.new("RGB", (8, 4), (0, 0, 0))
            wide.putpixel((3, 2), (255, 255, 255))
            original_path = root / "original.bmp"
            wide_path = root / "wide.bmp"
            original.save(original_path)
            wide.save(wide_path)

            report = compare(original_path, wide_path, root / "pair")
            self.assertEqual(report["changed_pixels_threshold_8"], 1)
            self.assertTrue((root / "pair_side_by_side.png").is_file())
            self.assertTrue((root / "pair_diff_x4.png").is_file())
            self.assertTrue((root / "pair.json").is_file())

    def test_threshold_counts_single_channel_rgb_differences(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            original = Image.new("RGB", (3, 1), (0, 0, 0))
            wide = Image.new("RGB", (3, 1), (0, 0, 0))
            wide.putpixel((0, 0), (9, 0, 0))
            wide.putpixel((1, 0), (0, 9, 0))
            wide.putpixel((2, 0), (0, 0, 9))
            original_path = root / "original.png"
            wide_path = root / "wide.png"
            original.save(original_path)
            wide.save(wide_path)

            report = compare(original_path, wide_path, root / "rgb")

            self.assertEqual(report["changed_pixels_threshold_8"], 3)
            self.assertEqual(report["difference_bbox_threshold_8"], (0, 0, 3, 1))

    def test_rejects_different_dimensions(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            Image.new("RGB", (8, 4)).save(root / "a.png")
            Image.new("RGB", (9, 4)).save(root / "b.png")
            with self.assertRaises(ValueError):
                compare(root / "a.png", root / "b.png", root / "out")


if __name__ == "__main__":
    unittest.main()
