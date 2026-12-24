#!/usr/bin/env python3
"""Validate the binary contracts consumed by the Switch engine.

This checker intentionally uses only the standard library so it can run in CI
without a ROM, Pillow, devkitPro, or generated game assets.
"""
import argparse
import struct
from pathlib import Path


def _u16(data, off):
    return struct.unpack_from("<H", data, off)[0]


def validate_lvm2(data):
    if len(data) < 24 or data[:4] != b"LVM2":
        return "invalid LVM2 header"
    width, height, tile_px, map_w, map_h, tile_count, colors, bg_w, bg_h = struct.unpack_from("<9H", data, 4)
    bpp, reserved = data[22], data[23]
    if bpp not in (4, 8):
        return "invalid LVM2 bpp"
    if reserved != 0:
        return "invalid LVM2 reserved byte"
    if (
        not tile_px
        or not map_w
        or not map_h
        or colors > 256
        or width != map_w * tile_px
        or height != map_h * tile_px
    ):
        return "inconsistent LVM2 dimensions"
    need = 24 + colors * 3 + map_w * map_h * 2 + bg_w * bg_h * 2
    need += tile_count * tile_px * tile_px
    if len(data) < need + 2:
        return "truncated LVM2 payload"
    objects = _u16(data, need)
    if objects > 512:
        return "too many LVM2 objects"
    expected = need + 2 + objects * 14
    if len(data) < expected:
        return "truncated LVM2 object table"
    if len(data) > expected:
        return "unexpected trailing LVM2 data"
    return None


def validate_lsp2(data):
    if len(data) < 12 or data[:4] != b"LSP2":
        return "invalid LSP2 header"
    width, height, frames, reserved = struct.unpack_from("<4H", data, 4)
    if reserved != 0:
        return "invalid LSP2 reserved word"
    # Runtime passes height * frames to SDL_CreateTexture as a signed int.
    if height * frames > 0x7FFFFFFF:
        return "inconsistent or truncated LSP2 payload"
    need = 12 + width * height * frames * 4
    if not width or not height or not frames or len(data) != need:
        return "inconsistent or truncated LSP2 payload"
    return None


def validate_lft2(data):
    if len(data) < 12 or data[:4] != b"LFT2":
        return "invalid LFT2 header"
    width, height, glyphs, reserved = struct.unpack_from("<4H", data, 4)
    if reserved != 0:
        return "invalid LFT2 reserved word"
    need = 12 + width * height * glyphs * 4
    if width != 8 or height != 8 or not glyphs or len(data) != need:
        return "inconsistent or truncated LFT2 payload"
    return None


def validate_txt2(data):
    if len(data) < 6 or data[:4] != b"TXT2":
        return "invalid TXT2 header"
    count = _u16(data, 4)
    off = 6
    for _ in range(count):
        if off + 8 > len(data):
            return "truncated TXT2 record header"
        size = _u16(data, off + 6)
        off += 8 + size
        if off > len(data):
            return "truncated TXT2 text"
    if off != len(data):
        return "unexpected trailing TXT2 data"
    return None


VALIDATORS = {"lvm2": validate_lvm2, "lsp2": validate_lsp2, "lft2": validate_lft2, "txt2": validate_txt2}


def validate_file(path):
    suffix = path.suffix.lower().lstrip(".")
    if suffix == "txt2":
        suffix = "txt2"
    validator = VALIDATORS.get(suffix)
    if validator is None:
        return None
    return validator(path.read_bytes())


def self_test():
    lvm = b"LVM2" + struct.pack("<9H", 8, 8, 8, 1, 1, 1, 1, 0, 0) + b"\x08\x00" + b"\0\0\0" + b"\0\0" + b"\0" * 64 + struct.pack("<H", 0)
    assert validate_lvm2(lvm) is None
    lsp = b"LSP2" + struct.pack("<4H", 2, 2, 1, 0) + bytes(16)
    assert validate_lsp2(lsp) is None
    lft = b"LFT2" + struct.pack("<4H", 8, 8, 1, 0) + bytes(8 * 8 * 4)
    assert validate_lft2(lft) is None
    txt = b"TXT2" + struct.pack("<H", 1) + struct.pack("<HhhH", 7, 8, 9, 3) + b"abc"
    assert validate_txt2(txt) is None
    print("engine asset format self-test: 4/4 passed")


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("root", nargs="?", type=Path, help="engine_assets directory or one asset")
    ap.add_argument("--self-test", action="store_true")
    args = ap.parse_args()
    if args.self_test:
        self_test()
        return 0
    if not args.root:
        ap.error("provide an asset path or use --self-test")
    paths = [args.root] if args.root.is_file() else [p for p in args.root.rglob("*") if p.is_file()]
    failures = []
    for path in paths:
        error = validate_file(path)
        if error:
            failures.append(f"{path}: {error}")
    if failures:
        print("\n".join(failures))
        return 1
    print(f"validated {len(paths)} files")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
