#!/usr/bin/env python3
"""Convert layered PNG art into color-key BMPs used by the Switch SDL2 renderer."""
from __future__ import annotations

import argparse
from pathlib import Path

from PIL import Image

WIDTH = 1280
HEIGHT = 720
FLAG_FRAMES = 8
KEY = (255, 0, 254)
LAYERS = (
    "sky",
    "clouds_far",
    "clouds_near",
    "ocean",
    "ship",
    "flag_strip",
    "foam",
)


def prepare_assets(input_dir: Path, output_dir: Path,
                   width: int = WIDTH, height: int = HEIGHT) -> None:
    if width <= 0 or height <= 0:
        raise ValueError("output dimensions must be positive")

    missing = [name for name in LAYERS if not (input_dir / f"{name}.png").is_file()]
    if missing:
        raise FileNotFoundError("missing PNG layers: " + ", ".join(missing))

    output_dir.mkdir(parents=True, exist_ok=True)
    for name in LAYERS:
        path = input_dir / f"{name}.png"
        with Image.open(path) as source:
            rgba = source.convert("RGBA")
            if name == "flag_strip":
                if (rgba.height % FLAG_FRAMES != 0 or rgba.width > 512 or
                        rgba.height // FLAG_FRAMES > 256):
                    raise ValueError(
                        f"{path}: flag_strip.png must be eight equal vertical frames, "
                        "at most 512x256 pixels each"
                    )
                expected_size = rgba.size  # Preserve the compact cropped banner dimensions.
            else:
                expected_size = (width, height)
                if rgba.size != expected_size:
                    rgba = rgba.resize(expected_size, Image.Resampling.NEAREST)

            pixels = rgba.load()
            has_alpha = name != "sky"
            if not has_alpha and rgba.getchannel("A").getextrema() != (255, 255):
                raise ValueError(f"{path}: sky.png must be fully opaque")
            output = Image.new("RGB", expected_size, KEY)
            out_pixels = output.load()

            for y in range(expected_size[1]):
                for x in range(expected_size[0]):
                    red, green, blue, alpha = pixels[x, y]
                    if has_alpha:
                        if alpha == 0:
                            continue
                        if alpha < 255:
                            # BMP color-key files cannot represent partial alpha.
                            raise ValueError(
                                f"{path}: partial alpha at ({x}, {y}); use binary alpha"
                            )
                    if (red, green, blue) == KEY:
                        raise ValueError(
                            f"{path}: opaque pixel collides with reserved key at ({x}, {y})"
                        )
                    out_pixels[x, y] = (red, green, blue)

            output.save(output_dir / f"{name}.bmp", format="BMP")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input_dir", type=Path, help="folder containing the seven source PNG layers")
    parser.add_argument("output_dir", type=Path, help="folder where the seven BMPs are written")
    parser.add_argument("--width", type=int, default=WIDTH)
    parser.add_argument("--height", type=int, default=HEIGHT)
    args = parser.parse_args()

    try:
        prepare_assets(args.input_dir, args.output_dir, args.width, args.height)
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
    print(f"Prepared {len(LAYERS)} Hybrid opening layers at {args.width}x{args.height}; flag strip has {FLAG_FRAMES} frames.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
