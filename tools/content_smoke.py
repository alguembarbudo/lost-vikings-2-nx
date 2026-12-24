#!/usr/bin/env python3
"""Run a host-side smoke check over a generated engine asset tree."""
import argparse
import struct
import sys
from pathlib import Path, PurePosixPath, PureWindowsPath

# When invoked as ``python tools/content_smoke.py``, Python puts ``tools/``
# rather than the repository root on sys.path.  Add the root so the same CLI
# also works from CI and from a clean checkout.
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from tools.validate_engine_assets import validate_file
from tools.validate_entity_manifest import validate as validate_entities


def read_levels_manifest(path):
    """Return level rows and parse errors from the engine TSV manifest."""
    rows = []
    errors = []
    for line_no, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not raw or raw.startswith("#"):
            continue
        fields = raw.split("\t")
        if len(fields) != 7:
            errors.append(f"{path}:{line_no}: expected 7 tab-separated fields")
            continue
        level_id, short, name, filename, width, height, next_id = fields
        try:
            row = {
                "id": int(level_id),
                "short": short,
                "name": name,
                "file": filename,
                "width": int(width),
                "height": int(height),
                "next": int(next_id),
                "line": line_no,
            }
        except ValueError:
            errors.append(f"{path}:{line_no}: invalid numeric field")
            continue
        if row["id"] in {item["id"] for item in rows}:
            errors.append(f"{path}:{line_no}: duplicate level id {row['id']}")
        rows.append(row)
    return rows, errors


def _lvm2_dimensions(path):
    data = path.read_bytes()
    if len(data) < 8 or data[:4] != b"LVM2":
        return None
    return struct.unpack_from("<HH", data, 4)


def validate_content(root, strict_entities=False):
    """Return ``(errors, warnings, level_count, format_count)``."""
    root = Path(root)
    errors = []
    warnings = []
    levels_manifest = root / "levels.txt"
    levels_dir = root / "levels"
    if not levels_manifest.is_file():
        return [f"missing levels manifest: {levels_manifest}"], [], 0, 0
    if not levels_dir.is_dir():
        return [f"missing levels directory: {levels_dir}"], [], 0, 0

    rows, parse_errors = read_levels_manifest(levels_manifest)
    errors.extend(parse_errors)
    by_id = {row["id"]: row for row in rows}
    referenced = set()
    for row in rows:
        filename = row["file"]
        posix_rel = PurePosixPath(filename.replace("\\", "/"))
        windows_rel = PureWindowsPath(filename)
        if (
            not filename
            or not posix_rel.parts
            or "\\" in filename
            or posix_rel.is_absolute()
            or windows_rel.is_absolute()
            or windows_rel.drive
            or windows_rel.root
            or any(
                ord(char) < 32 or char in '<>:"|?*'
                for part in posix_rel.parts
                for char in part
            )
            or any(part.endswith((".", " ")) for part in posix_rel.parts)
            or any(
                part.split(".", 1)[0].upper()
                in {"CON", "PRN", "AUX", "NUL",
                    *(f"COM{i}" for i in range(1, 10)),
                    *(f"LPT{i}" for i in range(1, 10))}
                for part in posix_rel.parts
            )
            or ".." in posix_rel.parts
            or ".." in windows_rel.parts
        ):
            errors.append(f"levels.txt:{row['line']}: unsafe level path {filename}")
            continue
        rel = Path(filename)
        if rel.as_posix() in referenced:
            errors.append(f"levels.txt:{row['line']}: duplicate level file {row['file']}")
        referenced.add(rel.as_posix())
        path = root / rel
        if not path.is_file():
            errors.append(f"levels.txt:{row['line']}: missing level {row['file']}")
            continue
        error = validate_file(path)
        if error:
            errors.append(f"{path}: {error}")
            continue
        dimensions = _lvm2_dimensions(path)
        if dimensions != (row["width"], row["height"]):
            errors.append(
                f"{path}: manifest dimensions {row['width']}x{row['height']} "
                f"do not match LVM2 {dimensions[0]}x{dimensions[1]}"
            )
        if row["next"] not in by_id:
            errors.append(f"{path}: next level id {row['next']} is not in levels.txt")

    actual = {path.relative_to(root).as_posix() for path in levels_dir.glob("*.lvm2")}
    for rel in sorted(actual - referenced):
        errors.append(f"unreferenced level file: {rel}")
    for rel in sorted(referenced - actual):
        errors.append(f"manifest level file is not an LVM2 file: {rel}")

    format_count = 0
    for path in root.rglob("*"):
        if not path.is_file():
            continue
        if path.suffix.lower().lstrip(".") not in {"lvm2", "lsp2", "lft2", "txt2"}:
            continue
        format_count += 1
        error = validate_file(path)
        if error:
            errors.append(f"{path}: {error}")

    entity_errors, missing, _, _ = validate_entities(root, strict=strict_entities)
    errors.extend(entity_errors)
    if missing and not strict_entities:
        warnings.append(f"{len(missing)} entity kinds have no manifest entry")
    return errors, warnings, len(rows), format_count


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path, help="engine_assets directory")
    parser.add_argument("--strict-entities", action="store_true")
    args = parser.parse_args()
    errors, warnings, levels, formats = validate_content(args.root, args.strict_entities)
    print(f"content smoke: {levels} manifest levels, {formats} binary assets")
    for warning in warnings:
        print(f"warning: {warning}")
    if errors:
        print("\n".join(errors))
        return 1
    print("content smoke: OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
