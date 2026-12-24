#!/usr/bin/env python3
import struct
import tempfile
import unittest
from pathlib import Path

from tools.validate_engine_assets import (
    self_test,
    validate_lft2,
    validate_lsp2,
    validate_lvm2,
    validate_txt2,
)
from tools.validate_entity_manifest import read_manifest, read_level_kinds, validate
from tools.content_smoke import read_levels_manifest, validate_content


class EngineFormatTests(unittest.TestCase):
    def test_binary_contracts(self):
        self_test()

    def test_truncated_payloads_are_rejected(self):
        self.assertIsNotNone(validate_lsp2(b"LSP2" + struct.pack("<4H", 2, 2, 1, 0)))
        self.assertIsNotNone(validate_lft2(b"LFT2" + struct.pack("<4H", 2, 2, 1, 0)))

    def test_lvm2_rejects_inconsistent_dimensions(self):
        data = b"LVM2" + struct.pack("<9H", 9, 8, 8, 1, 1, 1, 1, 0, 0) + b"\x08\x00"
        self.assertEqual(validate_lvm2(data), "inconsistent LVM2 dimensions")

    @staticmethod
    def _minimal_lvm2(bpp=8, reserved=0, objects=0, object_data=b"", trailing=b""):
        return (
            b"LVM2"
            + struct.pack("<9H", 8, 8, 8, 1, 1, 1, 1, 0, 0)
            + bytes((bpp, reserved))
            + bytes(3)  # one RGB palette entry
            + bytes(2)  # one foreground map entry
            + bytes(64)  # one 8x8 tile
            + struct.pack("<H", objects)
            + object_data
            + trailing
        )

    def test_lvm2_accepts_both_supported_bpp_values(self):
        for bpp in (4, 8):
            with self.subTest(bpp=bpp):
                self.assertIsNone(validate_lvm2(self._minimal_lvm2(bpp=bpp)))

    def test_lvm2_rejects_unsupported_bpp_and_reserved_byte(self):
        self.assertEqual(
            validate_lvm2(self._minimal_lvm2(bpp=0)),
            "invalid LVM2 bpp",
        )
        self.assertEqual(
            validate_lvm2(self._minimal_lvm2(bpp=2)),
            "invalid LVM2 bpp",
        )
        self.assertEqual(
            validate_lvm2(self._minimal_lvm2(reserved=1)),
            "invalid LVM2 reserved byte",
        )

    def test_lvm2_rejects_object_count_above_runtime_limit(self):
        self.assertEqual(
            validate_lvm2(self._minimal_lvm2(objects=513)),
            "too many LVM2 objects",
        )

    def test_lvm2_rejects_truncated_object_table_and_trailing_bytes(self):
        self.assertEqual(
            validate_lvm2(self._minimal_lvm2(objects=1)),
            "truncated LVM2 object table",
        )
        self.assertEqual(
            validate_lvm2(self._minimal_lvm2(trailing=b"\x00")),
            "unexpected trailing LVM2 data",
        )

    def test_lsp2_rejects_runtime_texture_height_overflow(self):
        data = b"LSP2" + struct.pack("<4H", 1, 65535, 65535, 0)
        self.assertEqual(
            validate_lsp2(data),
            "inconsistent or truncated LSP2 payload",
        )

    def test_lsp2_rejects_reserved_and_trailing_bytes(self):
        data = b"LSP2" + struct.pack("<4H", 2, 2, 1, 0) + bytes(16)
        self.assertIsNone(validate_lsp2(data))
        self.assertEqual(validate_lsp2(data[:-1]), "inconsistent or truncated LSP2 payload")
        self.assertEqual(validate_lsp2(data + b"\\x00"), "inconsistent or truncated LSP2 payload")
        bad_reserved = b"LSP2" + struct.pack("<4H", 2, 2, 1, 1) + bytes(16)
        self.assertEqual(validate_lsp2(bad_reserved), "invalid LSP2 reserved word")

    def test_lft2_requires_runtime_dimensions_and_zero_reserved(self):
        data = b"LFT2" + struct.pack("<4H", 8, 8, 1, 0) + bytes(8 * 8 * 4)
        self.assertIsNone(validate_lft2(data))
        bad_dimensions = b"LFT2" + struct.pack("<4H", 2, 2, 1, 0) + bytes(16)
        self.assertEqual(validate_lft2(bad_dimensions), "inconsistent or truncated LFT2 payload")
        bad_reserved = b"LFT2" + struct.pack("<4H", 8, 8, 1, 1) + bytes(8 * 8 * 4)
        self.assertEqual(validate_lft2(bad_reserved), "invalid LFT2 reserved word")

    def test_txt2_rejects_trailing_bytes(self):
        data = b"TXT2" + struct.pack("<H", 0) + b"unexpected"
        self.assertEqual(validate_txt2(data), "unexpected trailing TXT2 data")

    def test_entity_manifest_rejects_duplicate_kinds(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "entities.txt"
            path.write_text(
                "# kind\tfile\twidth\theight\trole\n"
                "7\t007.rgba\t2\t2\titem\n"
                "7\tother.rgba\t2\t2\tother\n",
                encoding="ascii",
            )
            rows, errors = read_manifest(path)
            self.assertIn(7, rows)
            self.assertTrue(any("duplicate kind" in error for error in errors))

    def test_entity_manifest_rejects_unsafe_sprite_path(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "entities.txt"
            path.write_text(
                "# kind\tfile\twidth\theight\trole\n"
                "7\t../outside.rgba\t2\t2\titem\n",
                encoding="ascii",
            )
            _, errors = read_manifest(path)
            self.assertTrue(any("unsafe sprite path" in error for error in errors))

    def test_entity_manifest_reads_lvm2_object_kinds(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            (root / "entities").mkdir()
            (root / "levels").mkdir()
            (root / "entities" / "entities.txt").write_text(
                "# kind\tfile\twidth\theight\trole\n"
                "7\t007.rgba\t1\t1\titem\n",
                encoding="ascii",
            )
            (root / "entities" / "007.rgba").write_bytes(bytes(4))
            # Minimal valid LVM2 with one 8x8 tile and one object of kind 7.
            header = b"LVM2" + struct.pack("<9H", 8, 8, 8, 1, 1, 1, 1, 0, 0) + b"\x08\x00"
            payload = bytes(3) + bytes(2) + bytes(64)
            obj = struct.pack("<hhhhHHH", 4, 4, 1, 1, 7, 32, 0)
            (root / "levels" / "test.lvm2").write_bytes(header + payload + struct.pack("<H", 1) + obj)
            self.assertEqual(read_level_kinds(root / "levels" / "test.lvm2"), {7})
            errors, missing, levels, kinds = validate(root, strict=True)
            self.assertEqual((errors, missing, levels, kinds), ([], {}, 1, 1))

    def test_content_smoke_checks_manifest_dimensions_and_next(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            (root / "entities").mkdir()
            (root / "levels").mkdir()
            (root / "entities" / "entities.txt").write_text(
                "# kind\tfile\twidth\theight\trole\n"
                "7\t007.rgba\t1\t1\titem\n",
                encoding="ascii",
            )
            (root / "entities" / "007.rgba").write_bytes(bytes(4))
            header = b"LVM2" + struct.pack("<9H", 8, 8, 8, 1, 1, 1, 1, 0, 0) + b"\x08\x00"
            payload = bytes(3) + bytes(2) + bytes(64)
            obj = struct.pack("<hhhhHHH", 4, 4, 1, 1, 7, 32, 0)
            level = root / "levels" / "test.lvm2"
            level.write_bytes(header + payload + struct.pack("<H", 1) + obj)
            (root / "levels.txt").write_text(
                "# id\tshort\tname\tfile\twidth\theight\tnext\n"
                "1\ttest\tTest\tlevels/test.lvm2\t8\t8\t1\n",
                encoding="utf-8",
            )
            rows, errors = read_levels_manifest(root / "levels.txt")
            self.assertEqual((len(rows), errors), (1, []))
            errors, warnings, levels, formats = validate_content(root, strict_entities=True)
            self.assertEqual((errors, warnings, levels, formats), ([], [], 1, 1))

    def test_content_smoke_rejects_duplicate_level_file(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            (root / "entities").mkdir()
            (root / "levels").mkdir()
            (root / "entities" / "entities.txt").write_text(
                "# kind\tfile\twidth\theight\trole\n"
                "7\t007.rgba\t1\t1\titem\n",
                encoding="ascii",
            )
            (root / "entities" / "007.rgba").write_bytes(bytes(4))
            header = b"LVM2" + struct.pack("<9H", 8, 8, 8, 1, 1, 1, 1, 0, 0) + b"\x08\x00"
            payload = bytes(3) + bytes(2) + bytes(64)
            obj = struct.pack("<hhhhHHH", 4, 4, 1, 1, 7, 32, 0)
            (root / "levels" / "test.lvm2").write_bytes(header + payload + struct.pack("<H", 1) + obj)
            (root / "levels.txt").write_text(
                "# id\tshort\tname\tfile\twidth\theight\tnext\n"
                "1\ttest\tTest\tlevels/test.lvm2\t8\t8\t1\n"
                "2\ttest2\tTest 2\tlevels/test.lvm2\t8\t8\t1\n",
                encoding="utf-8",
            )
            errors, _, _, _ = validate_content(root, strict_entities=True)
            self.assertTrue(any("duplicate level file" in error for error in errors))


if __name__ == "__main__":
    unittest.main()
