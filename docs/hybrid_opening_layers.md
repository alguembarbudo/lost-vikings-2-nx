# Hybrid opening: layered scene assets

The Hybrid widescreen renderer is an optional replacement for the DOS boat opening. It activates only when all six files below are present. If any file is missing or invalid, the engine falls back to the existing `intro.vb` movie player.

Place the generated files on the SD card at:

`sdmc:/switch/lost-vikings-2-nx/assets/opening_hybrid/`

Required layers (all 1280×720 full-canvas images):

| File | Contents | Transparency |
|---|---|---|
| `sky.bmp` | Star field / distant sky | Opaque |
| `clouds_far.bmp` | Far cloud bank | #FF00FE color key |
| `clouds_near.bmp` | Near cloud bank | #FF00FE color key |
| `ocean.bmp` | Ocean body / moving surface texture | #FF00FE color key |
| `ship.bmp` | Entire ship as one rigid layer: hull, mast, rigging, crow's nest and flag | #FF00FE color key |
| `foam.bmp` | Broken wave crests and foreground spray only | #FF00FE color key |

Prepare the BMP layers from transparent PNG source layers with:

```sh
python tools/prepare_hybrid_opening_assets.py ./opening_hybrid_png ./output/opening_hybrid
```

The input directory must contain `sky.png`, `clouds_far.png`, `clouds_near.png`, `ocean.png`, `ship.png` and `foam.png`. PNGs are resized with nearest-neighbor sampling to 1280×720. Opaque pixels that collide with the reserved color key are rejected rather than silently punched out.

## Composition and motion contract

Render order is sky → distant clouds → near clouds → ocean → ship → foreground foam. Only the ship layer receives vertical bobbing. Cloud planes, ocean and foam scroll independently; foam is deliberately a set of broken crests, not a continuous underline.

The ship layer must not contain any water or foam below the hull. The foam layer must not contain the ship. Make the horizontal edges tile seamlessly.

The current amplitudes and scroll speeds are initial artistic defaults, not measurements of the original game. They must be calibrated against a correct capture of the original boat sequence before calling the opening faithful.

This folder is optional. It does not change the SNES Original / Enhanced opening or any SNESRecomp runtime.
