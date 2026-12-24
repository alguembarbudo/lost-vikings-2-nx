#!/usr/bin/env python3
"""Cross-check level entity kinds against the exported entity manifest.

The check is intentionally independent of SDL, the ROM and devkitPro.  It can
run on a generated ``build/engine_assets`` tree or on a small fixture in CI.
Missing kinds are reported by default because the exporter deliberately keeps
weak visual correlations out of the runtime.  ``--strict`` turns those
diagnostics into a failing exit status for release/content gates.
"""
import argparse
import struct
from pathlib import Path, PurePosixPath, PureWindowsPath


ROLES = {
    "other", "item", "door", "npc", "enemy", "interact", "platform",
    "tile", "block", "bomb", "projectile", "hazard", "character",
}


def _u16(data, offset):
    return struct.unpack_from("<H", data, offset)[0]


def read_manifest(path):
    """Return ``kind -> row`` and a list of manifest errors."""
    rows = {}
    errors = []
    for line_no, raw in enumerate(path.read_text(encoding="ascii").splitlines(), 1):
        if not raw or raw.startswith("#"):
            continue
        fields = raw.split("\t")
        if len(fields) == 5:
            kind_text, filename, width_text, height_text, role = fields
            confidence = "high"  # legacy manifest format
        elif len(fields) == 6:
            kind_text, filename, width_text, height_text, role, confidence = fields
        else:
            errors.append(
                f"{path}:{line_no}: expected 5 legacy or 6 current tab-separated fields"
            )
            continue
        try:
            kind = int(kind_text)
            width = int(width_text)
            height = int(height_text)
        except ValueError:
            errors.append(f"{path}:{line_no}: invalid numeric field")
            continue
        if not 0 <= kind < 256:
            errors.append(f"{path}:{line_no}: kind outside byte range: {kind}")
        if kind in rows:
            errors.append(f"{path}:{line_no}: duplicate kind: {kind}")
        if width <= 0 or height <= 0:
            errors.append(f"{path}:{line_no}: non-positive dimensions for kind {kind}")
        if role not in ROLES:
            errors.append(f"{path}:{line_no}: unknown role {role!r}")
        if confidence not in {"high", "low"}:
            errors.append(f"{path}:{line_no}: unknown confidence {confidence!r}")
        # The manifest must be portable across POSIX and Windows hosts.
        # Backslashes and drive-qualified paths otherwise bypass Path.parts on
        # POSIX but become separators/absolute paths when consumed on Windows.
        posix_path = PurePosixPath(filename)
        windows_path = PureWindowsPath(filename)
        if (
            not filename
            or not posix_path.parts
            or "\\" in filename
            or posix_path.is_absolute()
            or windows_path.is_absolute()
            or bool(windows_path.drive)
            or any(
                ord(char) < 32 or char in '<>:"|?*'
                for part in posix_path.parts
                for char in part
            )
            or any(part.endswith((".", " ")) for part in posix_path.parts)
            or any(
                part.split(".", 1)[0].upper()
                in {"CON", "PRN", "AUX", "NUL",
                    *(f"COM{i}" for i in range(1, 10)),
                    *(f"LPT{i}" for i in range(1, 10))}
                for part in posix_path.parts
            )
            or ".." in posix_path.parts
            or ".." in windows_path.parts
        ):
            errors.append(f"{path}:{line_no}: unsafe sprite path {filename!r}")
            continue
        rows[kind] = {
            "file": filename,
            "width": width,
            "height": height,
            "role": role,
            "confidence": confidence,
            "line": line_no,
        }
    return rows, errors


def read_level_kinds(path):
    """Return the unique kinds from a complete LVM2 object table."""
    data = path.read_bytes()
    if len(data) < 24 or data[:4] != b"LVM2":
        raise ValueError("invalid LVM2 header")
    width, height, tile_px, map_w, map_h, tile_count, colors, bg_w, bg_h = struct.unpack_from(
        "<9H", data, 4
    )
    bpp, reserved = data[22], data[23]
    if bpp not in (4, 8):
        raise ValueError("invalid LVM2 bpp")
    if reserved != 0:
        raise ValueError("invalid LVM2 reserved byte")
    if (
        colors > 256
        or not tile_px
        or not map_w
        or not map_h
        or width != map_w * tile_px
        or height != map_h * tile_px
    ):
        raise ValueError("inconsistent LVM2 dimensions")
    # Match the runtime's signed-int pixel indexing limit.
    if width * height > 0x7FFFFFFF:
        raise ValueError("LVM2 size overflow")
    tiles_offset = 24 + colors * 3 + map_w * map_h * 2 + bg_w * bg_h * 2
    need = tiles_offset + tile_count * tile_px * tile_px
    if len(data) < need + 2:
        raise ValueError("truncated LVM2 payload")
    if any(pixel and pixel >= colors for pixel in data[tiles_offset:need]):
        raise ValueError("invalid LVM2 tile palette index")
    count = _u16(data, need)
    if count > 512:
        raise ValueError("too many LVM2 objects")
    table_end = need + 2 + count * 14
    if len(data) < table_end:
        raise ValueError("truncated LVM2 object table")
    if len(data) > table_end:
        raise ValueError("unexpected trailing LVM2 data")
    return {_u16(data, need + 2 + index * 14 + 8) for index in range(count)}


def validate(root, strict=False):
    """Return ``(errors, missing, level_count, kind_count)`` for an asset root."""
    root = Path(root).resolve()
    errors = []
    missing = {}
    try:
        entities_root = (root / "entities").resolve()
        entities_root.relative_to(root)
        levels_dir = (root / "levels").resolve()
        levels_dir.relative_to(root)
    except (OSError, RuntimeError, ValueError):
        return ["entities/ or levels/ directory escapes asset root"], {}, 0, 0

    manifest_path = entities_root / "entities.txt"
    try:
        manifest_path.resolve().relative_to(entities_root)
    except (OSError, RuntimeError, ValueError):
        return [f"manifest path escapes entities directory: {manifest_path}"], {}, 0, 0

    if not manifest_path.is_file():
        return [f"missing manifest: {manifest_path}"], {}, 0, 0
    if not levels_dir.is_dir():
        return [f"missing levels directory: {levels_dir}"], {}, 0, 0

    manifest, manifest_errors = read_manifest(manifest_path)
    errors.extend(manifest_errors)
    for kind, row in manifest.items():
        relative = PurePosixPath(row["file"])
        try:
            sprite_path = entities_root.joinpath(*relative.parts).resolve()
            sprite_path.relative_to(entities_root)
        except (OSError, RuntimeError, ValueError):
            errors.append(f"kind {kind}: unsafe sprite path {row['file']!r}")
            continue
        expected = row["width"] * row["height"] * 4
        if not sprite_path.is_file():
            errors.append(f"kind {kind}: missing sprite {sprite_path.name}")
        elif sprite_path.stat().st_size < expected:
            errors.append(f"kind {kind}: truncated sprite {sprite_path.name}")

    used = set()
    level_count = 0
    for level_path in sorted(levels_dir.glob("*.lvm2")):
        level_count += 1
        try:
            resolved_level = level_path.resolve()
            resolved_level.relative_to(levels_dir)
        except (OSError, RuntimeError, ValueError):
            errors.append(f"unsafe level path: {level_path.name}")
            continue
        try:
            kinds = read_level_kinds(resolved_level)
        except ValueError as exc:
            errors.append(f"{level_path}: {exc}")
            continue
        used.update(kinds)
        for kind in sorted(kinds - manifest.keys()):
            missing.setdefault(kind, []).append(level_path.name)

    if strict:
        for kind, levels in sorted(missing.items()):
            errors.append(f"kind {kind} has no manifest entry in {', '.join(levels)}")
    return errors, missing, level_count, len(used)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path, help="engine_assets directory")
    parser.add_argument("--strict", action="store_true", help="fail on a kind without a manifest entry")
    args = parser.parse_args()
    errors, missing, level_count, kind_count = validate(args.root, strict=args.strict)
    print(f"entity manifest: {level_count} levels, {kind_count} distinct kinds")
    if missing:
        print(f"unmapped kinds: {len(missing)}")
        for kind, levels in sorted(missing.items()):
            print(f"  {kind}: {', '.join(levels)}")
    if errors:
        print("\n".join(errors))
        return 1
    print("entity manifest check: OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
