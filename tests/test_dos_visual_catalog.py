import json
import struct
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from tools import dos_visual_catalog as catalog_module

from tools.dos_visual_catalog import category, dos_catalog, parse_vb, write_markdown


class DosVisualCatalogTests(unittest.TestCase):
    def test_category_is_case_insensitive(self):
        self.assertEqual(category(".VB"), "video-fmv")
        self.assertEqual(category(".LVL"), "level")
        self.assertEqual(category(".SON"), "audio")
        self.assertEqual(category(".OBJ"), "other")

    def test_parse_vb_reads_siff_vbhd_fields(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "INTRO.VB"
            data = bytearray(96)
            data[:4] = b"SIFF"
            offset = 12
            data[offset:offset + 4] = b"VBHD"
            struct.pack_into("<6HBBH", data, offset + 8,
                             1, 320, 240, 0, 0, 1205, 8, 0, 22050)
            path.write_bytes(data)

            self.assertEqual(
                parse_vb(path),
                {
                    "dims": [320, 240],
                    "frames": 1205,
                    "audio_rate": 22050,
                    "format": "SIFF/VBV1",
                },
            )

    def test_parse_vb_rejects_missing_or_truncated_header(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "bad.VB"
            path.write_bytes(b"not a SIFF file")
            self.assertEqual(parse_vb(path), {})

            data = bytearray(24)
            data[:4] = b"SIFF"
            data[12:16] = b"VBHD"
            path.write_bytes(data)
            self.assertEqual(parse_vb(path), {})

    def test_catalog_detects_mesh_extension_and_data_magic_but_skips_exe_magic(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp) / "dos"
            root.mkdir()
            (root / "mesh.obj").write_bytes(b"vertex data")
            (root / "container.dat").write_bytes(b"3DS" + bytes(64))
            (root / "mesh-and-magic.obj").write_bytes(b"3DS" + bytes(64))
            (root / "program.exe").write_bytes(b"3DS" + bytes(64))
            (root / "INTRO.VB").write_bytes(
                b"SIFF" + bytes(8) + b"VBHD" +
                struct.pack("<I6HBBH", 16, 1, 320, 240, 0, 0, 100, 8, 0, 22050)
            )

            catalog = dos_catalog(str(root), None)
            hits = catalog["mesh_scan"]["mesh_extensions_found"]
            self.assertEqual(len(hits), 3)
            self.assertEqual(
                {item["file"] for item in hits},
                {"mesh.obj", "container.dat", "mesh-and-magic.obj"},
            )
            combined = next(item for item in hits if item["file"] == "mesh-and-magic.obj")
            self.assertIn("extensao de malha 3D", combined["why"])
            self.assertIn("magic 3DS", combined["why"])
            self.assertEqual(catalog["mesh_scan"]["files_scanned"], 3)

            vb = next(item for item in catalog["entries"]
                      if item.get("file") == "INTRO.VB")
            self.assertEqual(vb["dims"], [320, 240])
            self.assertEqual(vb["frames"], 100)
            self.assertEqual(vb["audio_rate"], 22050)

    def test_single_file_io_errors_are_reported_without_aborting_catalog(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp) / "dos"
            root.mkdir()
            bad = root / "A_BAD.VB"
            good = root / "Z_GOOD.VB"
            bad.write_bytes(b"unreadable SIFF")
            data = bytearray(96)
            data[:4] = b"SIFF"
            data[12:16] = b"VBHD"
            struct.pack_into("<6HBBH", data, 20,
                             1, 320, 240, 0, 0, 100, 8, 0, 22050)
            good.write_bytes(data)

            real_sha1 = catalog_module.sha1_short
            real_parse_vb = catalog_module.parse_vb

            def fail_hash(path):
                if Path(path).name == "A_BAD.VB":
                    raise OSError("simulated hash read failure")
                return real_sha1(path)

            def fail_vb(path):
                if Path(path).name == "A_BAD.VB":
                    raise OSError("simulated VB header read failure")
                return real_parse_vb(path)

            with patch.object(catalog_module, "sha1_short", side_effect=fail_hash), \
                 patch.object(catalog_module, "parse_vb", side_effect=fail_vb):
                catalog = dos_catalog(str(root), None)

            self.assertEqual(len(catalog["entries"]), 2)
            bad_entry = next(item for item in catalog["entries"]
                             if item["file"] == "A_BAD.VB")
            good_entry = next(item for item in catalog["entries"]
                              if item["file"] == "Z_GOOD.VB")
            self.assertIn("sha1:", bad_entry["read_error"])
            self.assertIn("VB header:", bad_entry["read_error"])
            self.assertEqual(good_entry["dims"], [320, 240])
            self.assertEqual(good_entry["frames"], 100)
            self.assertEqual(len(catalog["file_errors"]), 2)
            report = Path(temp) / "catalog.md"
            write_markdown(catalog, str(report))
            self.assertIn("Erros isolados de arquivo: 2.", report.read_text(encoding="utf-8"))

    def test_json_writer_round_trips_unicode_catalog_and_closes_file(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "nested" / "catalog.json"
            path.parent.mkdir()
            catalog = {"title": "nível — dragão", "entries": [{"id": "dos.ação"}]}

            catalog_module.write_json(catalog, str(path))

            raw = path.read_text(encoding="utf-8")
            self.assertIn("nível — dragão", raw)
            self.assertEqual(json.loads(raw), catalog)

    def test_malformed_lvl_does_not_hide_valid_levels_after_it(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp) / "dos"
            dos_dir = root / "DOS"
            dos_dir.mkdir(parents=True)

            valid = bytearray(32)
            valid[:4] = b"DATA"
            valid[8:12] = b"MAPD"
            struct.pack_into("<I", valid, 12, 28)
            valid[24:28] = b"RRLC"
            (dos_dir / "A_VALID.LVL").write_bytes(valid)
            (dos_dir / "BROKEN.LVL").write_bytes(b"not a DATA level")
            (dos_dir / "Z_VALID.LVL").write_bytes(valid)

            catalog = dos_catalog(str(root), None)
            self.assertEqual(catalog["levels"]["count"], 3)
            self.assertIn("BROKEN.LVL", catalog["levels"]["error"])
            self.assertEqual(catalog["levels"]["chunk_presence"].get("MAPD"), 2)

            report = Path(temp) / "catalog.md"
            write_markdown(catalog, str(report))
            self.assertIn("DOS/BROKEN.LVL", report.read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
