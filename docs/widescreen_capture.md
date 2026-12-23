# Deterministic widescreen capture

The runtime capture path is opt-in. Normal gameplay is unchanged unless
`sdmc:/switch/lost-vikings-2-nx/capture.cfg` exists with `enabled=1`.

Example configuration (use the same level, position and zoom for each pair):

```ini
enabled=1
level=12
position=center
aspect=original
scale=integer
zoom=3
settle_frames=2
output=volcano_center_87.bmp
```

Run once with `aspect=original` and an 8:7 filename, then change only
`aspect=widescreen` and `output` and run again. Repeat with
`position=left` and `position=right`. The level is the zero-based row
index in `assets/levels.txt`; use the same index for every pair.

Supported positions:
- `center`: group of Vikings near the level's horizontal midpoint.
- `left`: group at the left world boundary.
- `right`: group at the right world boundary.

The capture mode freezes player movement and entity interactions, loads the
requested level directly, renders the selected aspect, reads the 1280x720
frame before presentation, saves a BMP in the game asset root, and exits.
Set `enabled=0` or remove the file to return to normal startup. The output
must be a filename only (no directories); the asset root must be writable.

The capture mode is for visual diagnostics, not gameplay benchmarking. SDL
renderer output and driver differences can still affect pixels. Keep zoom,
level, position, scaling mode, build and renderer identical across each pair.
The 8:7 and 16:9 views intentionally contain different world spans, so a
nonzero pixel difference is expected.

## Compare a pair on the host

Install the repository requirements, then run:

```sh
python tools/compare_widescreen.py \
  --original captures/volcano_center_87.bmp \
  --widescreen captures/volcano_center_169.bmp \
  --out-prefix reports/volcano_center
```

The tool emits a side-by-side image, a 4x-amplified difference image and a
JSON report with dimensions, changed-pixel fraction, mean channel difference
and the changed-area bounding box. These metrics do not decide correctness:
inspect the HUD, player silhouettes, world-edge clipping and newly revealed
scenery in the images.

## Known scale behavior

With integer scaling, a wider camera span can select a smaller integer scale
to fit the same output. The report does not hide or normalize that effect.
Compare the actual rendered pair and record the configured zoom/scale.
