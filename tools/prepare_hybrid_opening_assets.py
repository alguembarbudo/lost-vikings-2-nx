#!/usr/bin/env python3
"""Convert layered PNG art into color-key BMPs used by the Switch SDL2 renderer."""
from __future__ import annotations

import argparse
from pathlib import Path

from PIL import Image, ImageChops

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


def choose_shared_water_seam(ocean: Image.Image, foam: Image.Image) -> int:
    """Choose one cyclic x-origin that minimizes the combined ocean/foam seam."""
    if ocean.size != foam.size:
        raise ValueError("ocean.png and foam.png must have identical dimensions")

    width, height = ocean.size
    ocean_px = ocean.load()
    foam_px = foam.load()
    best_cut = 0
    best_score = float("inf")

    for cut in range(width):
        score = 0.0
        for pixels in (ocean_px, foam_px):
            color_delta = 0
            opaque_channels = 0
            alpha_mismatches = 0
            left_x = (cut - 1) % width

            for y in range(height):
                left = pixels[left_x, y]
                right = pixels[cut, y]
                left_opaque = left[3] != 0
                right_opaque = right[3] != 0

                if left_opaque and right_opaque:
                    color_delta += (abs(left[0] - right[0]) +
                                    abs(left[1] - right[1]) +
                                    abs(left[2] - right[2]))
                    opaque_channels += 3
                elif left_opaque != right_opaque:
                    alpha_mismatches += 1

            if opaque_channels:
                score += color_delta / opaque_channels
            score += 255.0 * alpha_mismatches / height

        if score < best_score:
            best_score = score
            best_cut = cut

    return best_cut


def prepare_assets(input_dir: Path, output_dir: Path,
                   width: int = WIDTH, height: int = HEIGHT) -> int:
    if width <= 0 or height <= 0:
        raise ValueError("output dimensions must be positive")

    missing = [name for name in LAYERS if not (input_dir / f"{name}.png").is_file()]
    if missing:
        raise FileNotFoundError("missing PNG layers: " + ", ".join(missing))

    # Ocean and foam are scrolled as one water surface. Pick one shared
    # cyclic origin that minimizes the repeat seam in both layers.
    with Image.open(input_dir / "ocean.png") as ocean_source, \
            Image.open(input_dir / "foam.png") as foam_source:
        ocean_probe = ocean_source.convert("RGBA")
        foam_probe = foam_source.convert("RGBA")
        if ocean_probe.size != (width, height):
            ocean_probe = ocean_probe.resize((width, height), Image.Resampling.NEAREST)
        if foam_probe.size != (width, height):
            foam_probe = foam_probe.resize((width, height), Image.Resampling.NEAREST)
        water_seam = choose_shared_water_seam(ocean_probe, foam_probe)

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

            if name in ("ocean", "foam") and water_seam:
                rgba = ImageChops.offset(rgba, -water_seam, 0)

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

    return water_seam


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input_dir", type=Path, help="folder containing the seven source PNG layers")
    parser.add_argument("output_dir", type=Path, help="folder where the seven BMPs are written")
    parser.add_argument("--width", type=int, default=WIDTH)
    parser.add_argument("--height", type=int, default=HEIGHT)
    args = parser.parse_args()

    try:
        water_seam = prepare_assets(args.input_dir, args.output_dir, args.width, args.height)
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
    print(f"Prepared {len(LAYERS)} Hybrid opening layers at {args.width}x{args.height}; shared ocean/foam loop seam starts at x={water_seam}; flag strip has {FLAG_FRAMES} frames.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
