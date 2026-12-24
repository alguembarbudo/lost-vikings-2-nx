import struct
import tempfile
import unittest
from pathlib import Path

from tools.visual_catalog import (
    parse_lft2,
    parse_lsp2,
    parse_lvm2,
    parse_txt2,
    png_size,
)


class SnesVisualCatalogTests(unittest.TestCase):
    def test_png_size_validates_ihdr_and_dimensions(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "preview.png"
            signature = b"\x89PNG\r\n\x1a\n"
            path.write_bytes(
                signature + struct.pack(">I", 13) + b"IHDR" +
                struct.pack(">II", 256, 240)
            )
            self.assertEqual(png_size(path), (256, 240))

            path.write_bytes(signature + struct.pack(">I", 13) + b"IDAT" +
                             struct.pack(">II", 256, 240))
            self.assertIsNone(png_size(path))

            path.write_bytes(signature + struct.pack(">I", 12) + b"IHDR" +
                             struct.pack(">II", 256, 240))
            self.assertIsNone(png_size(path))

            path.write_bytes(signature + struct.pack(">I", 13) + b"IHDR" +
                             struct.pack(">II", 0, 240))
            self.assertIsNone(png_size(path))

            path.write_bytes(signature)
            self.assertIsNone(png_size(path))

            path.write_bytes(b"not a PNG")
            self.assertIsNone(png_size(path))

    def test_parse_lvm2_header(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "level.lvm2"
            path.write_bytes(
                b"LVM2" + struct.pack("<9H", 256, 224, 8, 64, 28, 100, 256, 64, 28)
                + bytes([8, 0])
            )
            info = parse_lvm2(path)
            self.assertEqual(info["dims"], (256, 224))
            self.assertEqual(info["tile_px"], 8)
            self.assertEqual(info["map_tiles"], (64, 28))
            self.assertEqual(info["tiles"], 100)
            self.assertEqual(info["colors"], 256)
            self.assertEqual(info["bg_tiles"], (64, 28))
            self.assertEqual(info["bpp"], 8)

    def test_parse_lsp2_lft2_and_txt2_headers(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            lsp = root / "player.lsp2"
            lsp.write_bytes(b"LSP2" + struct.pack("<3H", 32, 32, 12) + bytes(2))
            self.assertEqual(parse_lsp2(lsp), {
                "dims": (32, 384), "frame_dims": (32, 32), "frames": 12
            })

            lft = root / "font.lft2"
            lft.write_bytes(b"LFT2" + struct.pack("<4H", 8, 8, 80, 0))
            self.assertEqual(parse_lft2(lft), {"dims": (640, 8), "frames": 80})

            txt = root / "texts.txt2"
            txt.write_bytes(b"TXT2" + struct.pack("<H", 478))
            self.assertEqual(parse_txt2(txt), {"frames": 478})

    def test_parsers_reject_wrong_magic_and_short_headers(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            for name, parser in (
                ("level.lvm2", parse_lvm2),
                ("player.lsp2", parse_lsp2),
                ("font.lft2", parse_lft2),
                ("texts.txt2", parse_txt2),
            ):
                path = root / name
                path.write_bytes(b"BAD!" + bytes(32))
                self.assertIsNone(parser(path), name)
                path.write_bytes(name.encode("ascii")[:4])
                self.assertIsNone(parser(path), name)


if __name__ == "__main__":
    unittest.main()
