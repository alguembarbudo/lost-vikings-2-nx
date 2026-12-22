#!/usr/bin/env python3
"""Run SNES conversion twice and compare every generated file by SHA-256.

The ROM is read-only input. Both conversions write into separate temporary
directories, so this check does not touch the regular ``build/`` outputs.
"""
import argparse
import hashlib
import re
import subprocess
import sys
import tempfile
from pathlib import Path


STEPS = ("levels", "gfx", "sprites", "text")


def normalize_user_path(path):
    """Resolve a native path, including a Windows drive path under MSYS/WSL."""
    raw = str(path.expanduser())
    if sys.platform != "win32" and re.match(r"^[A-Za-z]:[\\/]", raw):
        cygpath = Path("/usr/bin/cygpath")
        if cygpath.is_file():
            raw = subprocess.run(
                [str(cygpath), "-u", raw], check=True, capture_output=True, text=True
            ).stdout.strip()
        else:
            drive = raw[0].lower()
            tail = raw[2:].replace("\\", "/").lstrip("/")
            raw = f"/mnt/{drive}/{tail}"
    return Path(raw).resolve()


def hash_tree(root):
    """Map relative file paths to (size, sha256), in stable path order."""
    root = Path(root)
    result = {}
    for path in sorted(p for p in root.rglob("*") if p.is_file()):
        digest = hashlib.sha256()
        with path.open("rb") as stream:
            for chunk in iter(lambda: stream.read(1024 * 1024), b""):
                digest.update(chunk)
        result[path.relative_to(root).as_posix()] = (path.stat().st_size, digest.hexdigest())
    return result


def _run_conversion(repo, rom, base, label, steps):
    output = base / label / "snes_assets"
    raw = base / label / "raw"
    command = [
        sys.executable,
        str(repo / "tools" / "snes_convert.py"),
        "--rom", str(rom),
        "--out", str(output),
        "--raw", str(raw),
        *steps,
    ]
    print(f"running conversion {label}: {' '.join(command)}", flush=True)
    subprocess.run(command, cwd=repo, check=True)
    return output.parent, raw


def compare_trees(first, second, label):
    left = hash_tree(first)
    right = hash_tree(second)
    if left == right:
        print(f"{label}: reproducible ({len(left)} files)")
        return []
    differences = []
    for name in sorted(left.keys() | right.keys()):
        if name not in left:
            differences.append(f"{label}: only in second run: {name}")
        elif name not in right:
            differences.append(f"{label}: only in first run: {name}")
        else:
            differences.append(f"{label}: content differs: {name}")
    return differences


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rom", type=Path, required=True, help="user-provided SNES ROM")
    parser.add_argument("steps", nargs="*", choices=STEPS, help="conversion steps (default: all)")
    args = parser.parse_args()
    repo = Path(__file__).resolve().parents[1]
    rom = normalize_user_path(args.rom)
    if not rom.is_file():
        parser.error(f"ROM does not exist: {rom}")
    steps = args.steps or list(STEPS)

    failures = []
    with tempfile.TemporaryDirectory(prefix="lv2-repro-") as temp:
        base = Path(temp)
        first_out, first_raw = _run_conversion(repo, rom, base, "run1", steps)
        second_out, second_raw = _run_conversion(repo, rom, base, "run2", steps)
        failures.extend(compare_trees(first_out, second_out, "converted assets"))
        failures.extend(compare_trees(first_raw, second_raw, "raw extracts"))
    if failures:
        print("\n".join(failures))
        return 1
    print("reproducibility check: OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
