#!/usr/bin/env python3
"""Print structural offsets from a DOS LV2 .LVL without extracting payloads.

This is a reverse-engineering aid, not a decoder. It reports named directory
entries and raw little-endian words following the observed ``LRCS`` marker.
No level bytes are copied to the output.
"""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import struct
import sys

import dos_audio


def u32le(data: bytes, offset: int) -> int:
    return struct.unpack_from("<I", data, offset)[0]


def probe(data: bytes, filename: str) -> dict:
    level = dos_audio.parse_lvl(data)
    markers = []
    cursor = 0
    while True:
        marker = data.find(b"LRCS", cursor)
        if marker < 0:
            break
        cursor = marker + 4
        fields = []
        if marker + 20 <= len(data):
            fields = [u32le(data, marker + 4 + i * 4) for i in range(4)]
        words = []
        stop = min(len(data), marker + 20 + 0x100)
        for offset in range(marker + 20, stop - 3, 4):
            value = u32le(data, offset)
            words.append({
                "at": offset,
                "value": value,
                "in_file_range": 0 < value < len(data),
            })
        markers.append({
            "offset": marker,
            "raw_fields_u32le": fields,
            "following_words": words,
        })

    return {
        "file": filename,
        "bytes": len(data),
        "rrlc_offset": level["rrlc_pos"],
        "directory_entries": level["directory_entries"],
        "raw_lrCS_markers": markers,
        "note": "Offsets and words are observations; no field semantics are assigned.",
    }


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("level", type=Path, help="DOS LV2 .LVL file")
    args = parser.parse_args(argv)
    try:
        result = probe(args.level.read_bytes(), args.level.name)
    except (OSError, ValueError, struct.error) as exc:
        parser.error(str(exc))
    json.dump(result, sys.stdout, indent=2)
    sys.stdout.write("\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
