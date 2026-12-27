# Hybrid opening: layered scene assets

The Hybrid widescreen renderer is an optional replacement for the DOS boat opening. It activates only when all seven files below are present. If any file is missing or invalid, the engine falls back to the existing `intro.vb` movie player.

Place the generated files on the SD card at:

`sdmc:/switch/lost-vikings-2-nx/assets/opening_hybrid/`

Required layers: six full-canvas 1280×720 images plus a compact eight-frame vertical flag strip:

| File | Contents | Transparency |
|---|---|---|
| `sky.bmp` | Star field / distant sky | Opaque |
| `clouds_far.bmp` | Far cloud bank | #FF00FE color key |
| `clouds_near.bmp` | Near cloud bank | #FF00FE color key |
| `ocean.bmp` | Ocean body / moving surface texture | #FF00FE color key |
| `ship.bmp` | Entire rigid ship: hull, mast, rigging and crow's nest; omit the flag cloth but keep its pole | #FF00FE color key |
| `flag_strip.bmp` | Eight compact, equally sized crops of the flag cloth only, stacked vertically; overlay position is configured relative to the 1280×720 ship canvas | #FF00FE color key |
| `foam.bmp` | Broken wave crests and foreground spray only | #FF00FE color key |

Prepare the BMP layers from transparent PNG source layers with:

```sh
python tools/prepare_hybrid_opening_assets.py ./opening_hybrid_png ./output/opening_hybrid
```

The input directory must contain `sky.png`, `clouds_far.png`, `clouds_near.png`, `ocean.png`, `ship.png`, `flag_strip.png` and `foam.png`. `flag_strip.png` must be an eight-frame vertical strip cropped tightly around the cloth (not the pole); all frames must have identical dimensions. The engine places this strip at the flag anchor on the mast, and it inherits the ship's vertical bob. The six full-canvas PNGs are resized with nearest-neighbor sampling to 1280×720; the compact flag strip keeps its source dimensions. Opaque pixels that collide with the reserved color key are rejected rather than silently punched out.

## Composition and motion contract

Render order is sky → distant clouds → near clouds → ocean → rigid ship → animated flag → foreground foam. Only the ship layer receives vertical bobbing. Cloud planes, ocean and foam scroll independently; foam is deliberately a set of broken crests, not a continuous underline.

The ship layer must not contain the flag cloth, any water or foam below the hull. The flag strip must contain only the flag cloth, not the pole or mast. The foam layer must not contain the ship. The asset-preparation tool selects one shared low-discontinuity horizontal origin for the ocean and foam layers before writing BMPs, so both layers wrap at the same seam and keep their registration. Keep both sources the same size.

The scene loop respects the renderer's VSync and only sleeps for any remaining 60 Hz frame budget. The Hybrid scene lifetime sums every VBV1 block duration (not only video-bearing blocks) and cross-checks it against the embedded 8-bit mono PCM duration (`audio_size / sample_rate`); it uses the longer duration and logs discrepancies above 250 ms to avoid cutting the soundtrack or scene short. Cloud parallax translates each full-canvas layer once without wrapping at the edges, since these art planes are not seamless horizontal tiles. The current amplitudes and scroll speeds are initial artistic defaults, not measurements of the original game. They must be calibrated against a correct capture of the original boat sequence before calling the opening faithful.

This folder is optional. It does not change the SNES Original / Enhanced opening or any SNESRecomp runtime.


## Movimento e calibração — defaults do pacote de referência

- Navio: `lv_opening_ship_bob_offset()`, amplitude inicial 10 px e período 2600 ms. O offset se aplica ao layer completo do navio.
- Bandeira: oito quadros compactos; troca a cada 160 ms, ancorada no mastro e deslocada verticalmente junto ao navio.
- Nuvens: parallax inicial de 2 px/s (distantes) e 5 px/s (próximas).
- Oceano e espuma: scroll comum inicial de 24 px/s para manter as cristas alinhadas à superfície. A espuma é fragmentada e pode cruzar a borda inferior do casco.
- Os valores acima são defaults artísticos para teste, não métricas extraídas da sequência original.
