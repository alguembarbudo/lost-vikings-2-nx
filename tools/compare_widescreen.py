#!/usr/bin/env python3
"""Compare deterministic SNES 8:7 and 16:9 captures without assuming pixel identity."""
from __future__ import annotations

import argparse
import json
from pathlib import Path

from PIL import Image, ImageChops, ImageEnhance


def compare(original_path: Path, widescreen_path: Path, prefix: Path) -> dict:
    original = Image.open(original_path).convert("RGB")
    widescreen = Image.open(widescreen_path).convert("RGB")
    if original.size != widescreen.size:
        raise ValueError(
            f"capture dimensions differ: {original.size} vs {widescreen.size}"
        )

    difference = ImageChops.difference(original, widescreen)
    histogram = difference.histogram()
    total_channel_delta = sum(
        value * count
        for channel in range(3)
        for value, count in enumerate(histogram[channel * 256:(channel + 1) * 256])
    )
    channel_samples = original.width * original.height * 3
    # Count a pixel when any RGB channel exceeds the threshold. Converting
    # to luminance first can hide saturated single-channel differences.
    channel_masks = [
        channel.point(lambda value: 255 if value > 8 else 0)
        for channel in difference.split()
    ]
    changed = ImageChops.lighter(
        ImageChops.lighter(channel_masks[0], channel_masks[1]),
        channel_masks[2],
    )
    changed_pixels = sum(changed.histogram()[1:])
    bbox = changed.getbbox()

    prefix.parent.mkdir(parents=True, exist_ok=True)
    side_by_side = Image.new("RGB", (original.width * 2, original.height))
    side_by_side.paste(original, (0, 0))
    side_by_side.paste(widescreen, (original.width, 0))
    side_path = prefix.with_name(prefix.name + "_side_by_side.png")
    diff_path = prefix.with_name(prefix.name + "_diff_x4.png")
    report_path = prefix.with_suffix(".json")
    side_by_side.save(side_path)
    ImageEnhance.Brightness(difference).enhance(4).save(diff_path)

    report = {
        "original": str(original_path),
        "widescreen": str(widescreen_path),
        "width": original.width,
        "height": original.height,
        "changed_pixels_threshold_8": changed_pixels,
        "changed_pixel_fraction": changed_pixels / (original.width * original.height),
        "mean_absolute_channel_difference": total_channel_delta / channel_samples,
        "difference_bbox_threshold_8": bbox,
        "side_by_side": str(side_path),
        "amplified_difference": str(diff_path),
        "note": (
            "Pixel differences are expected because the camera reveals a different "
            "horizontal world span and may use a different integer scale. Inspect "
            "HUD, player silhouettes, clipping and newly revealed scenery visually."
        ),
    }
    report_path.write_text(json.dumps(report, indent=2), encoding="utf-8")
    return report


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--original", required=True, type=Path, help="8:7 BMP/PNG")
    parser.add_argument("--widescreen", required=True, type=Path, help="16:9 BMP/PNG")
    parser.add_argument("--out-prefix", required=True, type=Path)
    args = parser.parse_args()
    report = compare(args.original, args.widescreen, args.out_prefix)
    print(json.dumps(report, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
