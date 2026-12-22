#!/usr/bin/env python3
import struct
import unittest

from tools.validate_engine_assets import (
    self_test,
    validate_lft2,
    validate_lsp2,
    validate_lvm2,
    validate_txt2,
)


class EngineFormatTests(unittest.TestCase):
    def test_binary_contracts(self):
        self_test()

    def test_truncated_payloads_are_rejected(self):
        self.assertIsNotNone(validate_lsp2(b"LSP2" + struct.pack("<4H", 2, 2, 1, 0)))
        self.assertIsNotNone(validate_lft2(b"LFT2" + struct.pack("<4H", 2, 2, 1, 0)))

    def test_lvm2_rejects_inconsistent_dimensions(self):
        data = b"LVM2" + struct.pack("<9H", 9, 8, 8, 1, 1, 1, 1, 0, 0) + b"\0\0"
        self.assertEqual(validate_lvm2(data), "inconsistent LVM2 dimensions")

    def test_txt2_rejects_trailing_bytes(self):
        data = b"TXT2" + struct.pack("<H", 0) + b"unexpected"
        self.assertEqual(validate_txt2(data), "unexpected trailing TXT2 data")


if __name__ == "__main__":
    unittest.main()
