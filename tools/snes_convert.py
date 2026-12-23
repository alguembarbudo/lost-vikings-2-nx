"""Convert The Lost Vikings 2 (SNES, USA) assets into PNG/JSON usable by a port.

Everything is read straight from the user's own ROM (via lv2_assets.py); no
pre-extracted files or third-party binaries are needed.

Usage:
    python snes_convert.py [--rom PATH] [--out DIR] [steps...]

Steps: levels, gfx, sprites, text   (default: run all)

Output (default <repo>/build/snes_assets):
    decompressed/   every raw asset after RLE/LZ decompression (341 .bin)
    palettes/       63 palette assets as .pal/.json/.png
    sprites/        playable character frames (erik, baelog, olaf, fang, scorch, special)
    levels/         47 level/cutscene/menu definitions (tilemap, tiles, palette, preview)
    gfx/            131 sprite/object/NPC/enemy/animation assets + contact sheets
    text/           478 text entries decoded from the ROM bonus/level text table
"""
import argparse
import glob
import json
import os
import re
import struct
import collections
from PIL import Image, ImageDraw

import lv2_assets

BASE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(BASE)
BUILD = os.path.join(REPO, "build")
RAW = os.path.join(BUILD, "raw")
OUT = os.path.join(BUILD, "snes_assets")
ROM = None

decompress = lv2_assets.decompress


# --------------------------------------------------------------------------- helpers
def u16(d, p):
    return d[p] | (d[p + 1] << 8)


def s16(d, p):
    v = u16(d, p)
    return v - 0x10000 if v & 0x8000 else v


def snes_to_rgb(w):
    return (((w & 31) * 255 // 31), (((w >> 5) & 31) * 255 // 31), (((w >> 10) & 31) * 255 // 31))


def pal_to_rgb(words):
    return [snes_to_rgb(w) for w in words]


def decode_4bpp_tile(b):
    """SNES 4bpp 8x8 tile (32 bytes) -> 8 rows x 8 palette indices."""
    px = [[0] * 8 for _ in range(8)]
    lo = []
    p = 0
    for y in range(8):
        lo.append((b[p], b[p + 1]))
        p += 2
    for y in range(8):
        b2, b3 = b[p], b[p + 1]
        p += 2
        for x in range(8):
            bit = 7 - x
            px[y][x] = (((lo[y][0] >> bit) & 1)
                        | (((lo[y][1] >> bit) & 1) << 1)
                        | (((b2 >> bit) & 1) << 2)
                        | (((b3 >> bit) & 1) << 3))
    return px


def decode_8bpp_tile(b):
    """SNES 8bpp 8x8 tile (64 bytes) -> 8 rows x 8 palette indices."""
    px = [[0] * 8 for _ in range(8)]
    lo = []
    p = 0
    for y in range(8):
        lo.append((b[p], b[p + 1]))
        p += 2
    hi = []
    for y in range(8):
        hi.append((b[p], b[p + 1]))
        p += 2
    for y in range(8):
        for x in range(8):
            bit = 7 - x
            lo_v = (((lo[y][0] >> bit) & 1) | (((lo[y][1] >> bit) & 1) << 1)
                    | (((b2 := 0) >> bit) & 1))
            px[y][x] = 0
    # real layout: 8 rows of 2 planes (planes 0,1), then 8 rows (planes 2,3),
    # then 8 rows (planes 4,5), then 8 rows (planes 6,7)
    rows = []
    p = 0
    for grp in range(4):
        for y in range(8):
            rows.append((b[p], b[p + 1]))
            p += 2
    out = [[0] * 8 for _ in range(8)]
    for y in range(8):
        for x in range(8):
            bit = 7 - x
            v = 0
            for grp in range(4):
                r0, r1 = rows[grp * 8 + y]
                v |= ((r0 >> bit) & 1) << (grp * 2)
                v |= ((r1 >> bit) & 1) << (grp * 2 + 1)
            out[y][x] = v
    return out


# --------------------------------------------------------------------------- step 0: extract raw assets from ROM
def step_extract(rom_path, raw_dir):
    rom = lv2_assets.load_rom(rom_path)
    md5 = lv2_assets.rom_md5(rom)
    if md5 != lv2_assets.ROM_MD5:
        print("warning: ROM md5 %s differs from the validated USA ROM %s" % (md5, lv2_assets.ROM_MD5))
    os.makedirs(raw_dir, exist_ok=True)
    assets = lv2_assets.extract_raw_assets(rom)
    files = {}
    for idx in sorted(assets):
        name, data = assets[idx]
        path = os.path.join(raw_dir, "%03d_%s.dat" % (idx, name))
        with open(path, "wb") as f:
            f.write(data)
        files[idx] = (name, path)
    print("extract: %d raw assets from ROM (md5 %s) -> %s" % (len(files), md5, raw_dir))
    return md5, files


# --------------------------------------------------------------------------- step 1: decompress everything
def step_decompress(cat, files):
    outdir = os.path.join(OUT, "decompressed")
    os.makedirs(outdir, exist_ok=True)
    manifest = []
    assets = {}
    for idx in sorted(files):
        name, path = files[idx]
        stored = open(path, "rb").read()
        compressed = False
        data = stored
        used = None
        try:
            dec, u = decompress(stored)
            if u == len(stored) and len(dec) > 0:
                # plausible only if size multiple of 16 or known odd sizes (defs)
                compressed = True
                data = dec
                used = u
        except Exception:
            pass
        assets[name] = data
        out_name = os.path.basename(path)[:-4] + ".bin"
        open(os.path.join(outdir, out_name), "wb").write(data)
        manifest.append({
            "index": idx, "name": name, "stored_size": len(stored),
            "data_size": len(data), "compressed": compressed,
            "u16_header": u16(stored, 0) if len(stored) >= 2 else None,
        })
    by_index = {m["index"]: m for m in manifest}
    json.dump({"rom": os.path.basename(ROM), "assets": manifest},
              open(os.path.join(OUT, "manifest.json"), "w"), indent=1)
    json.dump({"by_name": {m["name"]: m for m in manifest}},
              open(os.path.join(OUT, "manifest_by_name.json"), "w"), indent=1)
    print("decompress: %d assets, %d compressed" % (len(manifest), sum(1 for m in manifest if m["compressed"])))
    return assets, manifest, by_index


# --------------------------------------------------------------------------- step 2: palettes
def write_jasc_pal(path, name, words):
    lines = ["JASC-PAL", "0100", str(len(words))]
    for w in words:
        r, g, b = snes_to_rgb(w)
        lines.append("%d %d %d" % (r, g, b))
    open(path, "w").write("\n".join(lines) + "\n")


def write_palette_swatch(path, words, cols=16, sw=12):
    rows = (len(words) + cols - 1) // cols
    im = Image.new("RGB", (cols * sw, rows * sw))
    for i, w in enumerate(words):
        c = snes_to_rgb(w)
        for y in range(sw):
            for x in range(sw):
                im.putpixel(((i % cols) * sw + x, (i // cols) * sw + y), c)
    im.save(path)


def step_palettes(assets, manifest):
    outdir = os.path.join(OUT, "palettes")
    os.makedirs(outdir, exist_ok=True)
    palettes = {}
    for m in manifest:
        name = m["name"]
        if not name.startswith("palette"):
            continue
        data = assets[name]
        n = len(data) // 2
        words = list(struct.unpack("<%dH" % n, data[:n * 2]))
        palettes[name] = words
        base = "%03d_%s" % (m["index"], name)
        write_jasc_pal(os.path.join(outdir, base + ".pal"), name, words)
        write_palette_swatch(os.path.join(outdir, base + ".png"), words)
        json.dump({"name": name, "colors_snes_bgr555": ["%04X" % w for w in words],
                   "colors_rgb": [list(snes_to_rgb(w)) for w in words]},
                  open(os.path.join(outdir, base + ".json"), "w"), indent=1)
    print("palettes: %d assets -> %s" % (len(palettes), outdir))
    return palettes


# --------------------------------------------------------------------------- step 3: character frames
CHARS = [
    # key, display, palette asset, [frame assets]
    ("erik", "Erik", "palette_sprite_erik", ["frames_erik"]),
    ("baelog", "Baelog", "palette_sprite_baelog", ["frames_baelog"]),
    ("olaf", "Olaf", "palette_sprite_olaf", ["frames_olaf"]),
    ("fang", "Fang", "palette_sprite_fang", ["frames_fang"]),
    ("scorch", "Scorch", "palette_sprite_scorch", ["frames_scorch"]),
]


def frames_from_assets(assets, names, pal_rgb):
    """Decode 32x32 4bpp frames from one or more frame assets belonging to a char."""
    frames = []
    per_asset = []
    for asset_name in names:
        data = assets[asset_name]
        n = len(data) // 512
        per_asset.append(n)
        for f in range(n):
            blk = data[f * 512:(f + 1) * 512]
            img = Image.new("RGBA", (32, 32), (0, 0, 0, 0))
            for t in range(16):
                tx, ty = t % 4, t // 4
                px = decode_4bpp_tile(blk[t * 32:(t + 1) * 32])
                for y in range(8):
                    for x in range(8):
                        v = px[y][x]
                        if v != 0:
                            img.putpixel((tx * 8 + x, ty * 8 + y), pal_rgb[v] + (255,))
            frames.append(img)
    return frames, per_asset


def step_character_frames(assets, palettes, by_index):
    outdir = os.path.join(OUT, "sprites")
    os.makedirs(outdir, exist_ok=True)
    for key, disp, pal_name, frame_names in CHARS:
        words = palettes[pal_name]
        pal_rgb = pal_to_rgb(words)
        # each frame asset is stored under its own name twice in the metadata (two assets share the name)
        assets_for_char = []
        for m in by_index.values():
            if m["name"] in frame_names:
                raw_name = os.path.basename(glob.glob(os.path.join(RAW, "%03d_%s.dat" % (m["index"], m["name"])))[0])
                data = open(os.path.join(RAW, raw_name), "rb").read()
                assets_for_char.append((m["index"], data))
        assets_for_char.sort()
        frames = []
        chunks = []
        for idx, data in assets_for_char:
            n = len(data) // 512
            chunks.append({"index": idx, "frames": n, "bytes": len(data)})
            for f in range(n):
                blk = data[f * 512:(f + 1) * 512]
                img = Image.new("RGBA", (32, 32), (0, 0, 0, 0))
                for t in range(16):
                    tx, ty = t % 4, t // 4
                    px = decode_4bpp_tile(blk[t * 32:(t + 1) * 32])
                    for y in range(8):
                        for x in range(8):
                            v = px[y][x]
                            if v != 0:
                                img.putpixel((tx * 8 + x, ty * 8 + y), pal_rgb[v] + (255,))
                frames.append(img)
        cdir = os.path.join(outdir, key)
        os.makedirs(cdir, exist_ok=True)
        for i, im in enumerate(frames):
            im.save(os.path.join(cdir, "frame_%03d.png" % i))
        # contact sheet 10 columns, 3x scale
        cols = 10
        rows = (len(frames) + cols - 1) // cols
        sheet = Image.new("RGBA", (cols * 96, rows * 96), (40, 40, 60, 255))
        for i, im in enumerate(frames):
            sheet.alpha_composite(im.resize((96, 96), Image.NEAREST), ((i % cols) * 96, (i // cols) * 96))
        sheet.convert("RGB").save(os.path.join(cdir, "sheet.png"))
        json.dump({"character": disp, "palette": pal_name,
                   "palette_snes_bgr555": ["%04X" % w for w in words],
                   "palette_rgb": [list(c) for c in pal_rgb],
                   "frame_size": [32, 32], "frame_count": len(frames),
                   "source_assets": chunks},
                  open(os.path.join(cdir, "meta.json"), "w"), indent=1)
        # sprites crus para o motor: 'LSP2' + u16 l, a, n + RGBA por quadro
        engine_sprites = os.path.join(os.path.dirname(os.path.abspath(OUT)), "engine_assets", "sprites")
        os.makedirs(engine_sprites, exist_ok=True)
        with open(os.path.join(engine_sprites, key + ".lsp2"), "wb") as f:
            f.write(b"LSP2" + struct.pack("<HHHH", 32, 32, len(frames), 0))
            for im in frames:
                f.write(im.tobytes())
        print("frames %-6s: %d frames  (%s)" % (key, len(frames), ", ".join("%d:%d" % (c["index"], c["frames"]) for c in chunks)))
    # special frames: try palettes and render; choose palette_hud as preview
    data = assets["frames_special"]
    n = len(data) // 512
    odir = os.path.join(outdir, "special")
    os.makedirs(odir, exist_ok=True)
    for pname in ["palette_hud", "palette_dunno_02_w1_w2_w3_w4_w5_outroship", "palette_sprite_erik"]:
        pal_rgb = pal_to_rgb(palettes[pname])
        frames = []
        for f in range(n):
            blk = data[f * 512:(f + 1) * 512]
            img = Image.new("RGBA", (32, 32), (0, 0, 0, 0))
            for t in range(16):
                tx, ty = t % 4, t // 4
                px = decode_4bpp_tile(blk[t * 32:(t + 1) * 32])
                for y in range(8):
                    for x in range(8):
                        v = px[y][x]
                        if v != 0:
                            img.putpixel((tx * 8 + x, ty * 8 + y), pal_rgb[v] + (255,))
            frames.append(img)
        cols = 7
        rows = (n + cols - 1) // cols
        sheet = Image.new("RGBA", (cols * 96, rows * 96), (40, 40, 60, 255))
        for i, im in enumerate(frames):
            sheet.alpha_composite(im.resize((96, 96), Image.NEAREST), ((i % cols) * 96, (i // cols) * 96))
        sheet.convert("RGB").save(os.path.join(odir, "sheet_%s.png" % pname))
        if pname == "palette_hud":
            for i, im in enumerate(frames):
                im.save(os.path.join(odir, "frame_%03d.png" % i))
    print("frames special: %d frames" % n)


# --------------------------------------------------------------------------- step 4: texts (USA ROM)
def step_texts():
    rom = lv2_assets.load_rom(ROM)
    outdir = os.path.join(OUT, "text")
    os.makedirs(outdir, exist_ok=True)
    off = 0x89CA
    pos = 0
    allowed = set("ABCDEFGHIJKLMNOPQRSTUVWXYZ.\r!?', ()-+1234567890:/")
    no_size = {3, 4, 5, 341, 342, 343, 344, 345, 346, 347, 348, 349, 350, 351, 352, 353, 354, 356, 476}
    no_text = {287, 299}
    texts = []
    for index in range(478):
        box_w = box_h = -1
        if index not in no_size:
            box_w = rom[off]
            box_h = rom[off + 1]
            off += 2
        text = ""
        if index not in no_text:
            buf = bytearray()
            while True:
                c = rom[off]
                off += 1
                if c == 0:
                    break
                buf.append(c)
            raw = buf.decode("latin1")
            bad = [ch for ch in raw if ch not in allowed]
            if bad:
                raise ValueError("entry %d: unsupported chars %r in %r" % (index, bad, raw))
            text = raw
        texts.append({"index": index, "box_width": box_w, "box_height": box_h,
                      "text": text, "offset": off if False else None})
    end_off = off
    json.dump({"rom_offset": "0x89CA", "end_offset": "0x%X" % end_off, "count": len(texts),
               "entries": texts}, open(os.path.join(outdir, "texts.json"), "w"), indent=1, ensure_ascii=False)
    # textos crus para o motor: 'TXT2' + u16 n + (u16 índice, i16 caixa_w, i16 caixa_h, u16 tam, texto)
    engine_dir = os.path.join(os.path.dirname(os.path.abspath(OUT)), "engine_assets")
    os.makedirs(engine_dir, exist_ok=True)
    with open(os.path.join(engine_dir, "texts.txt2"), "wb") as f:
        f.write(b"TXT2" + struct.pack("<H", len(texts)))
        for t in texts:
            raw = t["text"].encode("latin1")
            f.write(struct.pack("<HhhH", t["index"], t["box_width"], t["box_height"], len(raw)))
            f.write(raw)
    print("engine: %d textos -> %s" % (len(texts), os.path.join(engine_dir, "texts.txt2")))
    with open(os.path.join(outdir, "texts.txt"), "w", encoding="utf-8") as f:
        for t in texts:
            f.write("[%03d] (%d,%d) %s\n" % (t["index"], t["box_width"], t["box_height"],
                                            t["text"].replace("\r", "\\r")))
    nonempty = sum(1 for t in texts if t["text"])
    print("texts: %d entries (%d non-empty), ROM end offset 0x%X" % (len(texts), nonempty, end_off))


# --------------------------------------------------------------------------- HUD
# O HUD do motor usa a arte original: borda (hud_border), folha de itens
# (hud_items) e retratos (hud_portrait_*). O arranjo nativo e 256x48:
#   - 3 retratos de 32x24 em x = 16 + 72*i, y = 16;
#   - grade 2x2 de itens 16x16 a direita de cada retrato (x = 48 + 72*i + 16*col,
#     y = 16 + 16*linha);
#   - lixeira em x = 224, y = 16.
# Isso segue o hud.cpp do AmiVikings2 (MPL-2.0) e foi conferido contra um frame
# dump da versao SNES: as dimensoes dos assets batem exatamente (retrato =
# 12 tiles 4bpp, item = 4 tiles, folha de itens = 96x96).
HUD_PORTRAIT_ORDER = [
    "hud_portrait_erik_active", "hud_portrait_baelog_active",
    "hud_portrait_olaf_active", "hud_portrait_fang_active",
    "hud_portrait_scorch_active",
    "hud_portrait_erik_inactive", "hud_portrait_baelog_inactive",
    "hud_portrait_olaf_inactive", "hud_portrait_fang_inactive",
    "hud_portrait_scorch_inactive",
    "hud_portrait_erik_dead", "hud_portrait_baelog_dead",
    "hud_portrait_olaf_dead", "hud_portrait_scorch_dead",
    "hud_portrait_fang_dead",
    "hud_portrait_unk1", "hud_portrait_unk2",
]

# Tilemap 32x6 da borda. Foi reconstruida casando cada celula 8x8 do asset
# hud_border com um frame dump de referencia do HUD SNES; 0x4000/0x8000 sao
# flip horizontal/vertical do tilemap da SNES. Celulas cobertas por retrato,
# itens ou texto usam o tile de preenchimento 6 (nao aparecem no resultado).
HUD_BORDER_MAP = [
    [92, 130, 133, 134, 137, 137, 137, 0x4086, 93, 142, 145, 133, 134, 137, 137, 137,
     0x4086, 93, 142, 145, 133, 134, 137, 137, 137, 0x4086, 93, 142, 145, 133, 148, 142],
    [131, 132, 135, 136, 138, 138, 138, 140, 143, 144, 146, 135, 136, 138, 138, 138,
     140, 143, 144, 146, 135, 136, 138, 138, 138, 140, 143, 144, 147, 135, 149, 31],
    [0, 1, 6, 6, 6, 6, 6, 6, 6, 6, 10, 6, 6, 6, 6, 6, 6, 6, 6, 10, 6, 6, 6, 6, 6, 6, 6, 6, 28, 29, 30, 31],
    [0, 1, 6, 6, 6, 6, 6, 6, 6, 6, 10, 6, 6, 6, 6, 6, 6, 6, 6, 10, 6, 6, 6, 6, 6, 6, 6, 6, 60, 61, 62, 31],
    [0, 1, 6, 6, 6, 6, 6, 6, 6, 6, 10, 6, 6, 6, 6, 6, 6, 6, 6, 10, 6, 6, 6, 6, 6, 6, 6, 6, 92, 93, 94, 31],
    [96, 97, 6, 6, 6, 101, 6, 6, 6, 6, 106, 6, 6, 6, 101, 6, 6, 6, 6, 106, 6, 6, 6, 101, 6, 6, 6, 6, 96, 125, 126, 127],
]


def _tile4(b):
    """Tile SNES 4bpp 8x8 -> 8 linhas de 8 indices de paleta."""
    px = [[0] * 8 for _ in range(8)]
    for y in range(8):
        p0, p1 = b[y * 2], b[y * 2 + 1]
        p2, p3 = b[16 + y * 2], b[16 + y * 2 + 1]
        for x in range(8):
            bit = 7 - x
            px[y][x] = (((p0 >> bit) & 1) | (((p1 >> bit) & 1) << 1) |
                        (((p2 >> bit) & 1) << 2) | (((p3 >> bit) & 1) << 3))
    return px


def _hud_rgba(tiles_px, pal, transparent_zero):
    w = len(tiles_px[0]) * 8
    h = len(tiles_px) * 8
    buf = bytearray(w * h * 4)
    for ty, row in enumerate(tiles_px):
        for tx, tile in enumerate(row):
            for y in range(8):
                for x in range(8):
                    v = tile[y][x]
                    o = ((ty * 8 + y) * w + tx * 8 + x) * 4
                    if v == 0 and transparent_zero:
                        continue
                    r, g, b = pal[v] if v < len(pal) else (255, 0, 255)
                    buf[o:o + 4] = bytes((r, g, b, 255))
    return bytes(buf), w, h


def step_engine_hud(dec_by_idx, names):
    """Exporta borda, retratos e folha de itens do HUD como RGBA para o motor."""
    idx = {}
    for i, n in names.items():
        idx.setdefault(n, i)
    need = ["palette_hud", "hud_border", "hud_items", "hud_cursor_up"] + HUD_PORTRAIT_ORDER
    missing = [n for n in need if n not in idx]
    if missing:
        print("  WARN HUD sem assets: %s" % ", ".join(missing))
        return
    pal = [snes_to_rgb(w) for w in struct.unpack("<16H", dec_by_idx[idx["palette_hud"]][:32])]
    engine_dir = os.path.join(os.path.dirname(os.path.abspath(OUT)), "engine_assets", "hud")
    os.makedirs(engine_dir, exist_ok=True)
    parts = []

    def save(name, data, w, h, extra=""):
        with open(os.path.join(engine_dir, name + ".rgba"), "wb") as f:
            f.write(data)
        parts.append("%s %d %d %s.rgba%s" % (name, w, h, name, extra))
        print("engine hud: %-10s %dx%d" % (name, w, h))

    # borda 256x48 montada a partir do tilemap
    border = dec_by_idx[idx["hud_border"]]
    tiles = [_tile4(border[t * 32:(t + 1) * 32]) for t in range(len(border) // 32)]
    grid = []
    for row in HUD_BORDER_MAP:
        out = []
        for cell in row:
            t = tiles[cell & 0x3FFF]
            if cell & 0x4000:
                t = [r[::-1] for r in t]
            if cell & 0x8000:
                t = t[::-1]
            out.append(t)
        grid.append(out)
    data, w, h = _hud_rgba(grid, pal, transparent_zero=False)
    save("hud_border", data, w, h)

    # retratos: tira vertical 32 x 24*n
    frames = []
    for name in HUD_PORTRAIT_ORDER:
        d = dec_by_idx[idx[name]]
        cells = [[_tile4(d[(r * 4 + c) * 32:(r * 4 + c + 1) * 32]) for c in range(4)] for r in range(3)]
        frames.extend(cells)
    data, w, h = _hud_rgba(frames, pal, transparent_zero=False)
    save("hud_portraits", data, w, h, " %d 24" % len(HUD_PORTRAIT_ORDER))

    # folha de itens 96x96 = 12x12 tiles
    d = dec_by_idx[idx["hud_items"]]
    cells = [[_tile4(d[(r * 12 + c) * 32:(r * 12 + c + 1) * 32]) for c in range(12)] for r in range(12)]
    data, w, h = _hud_rgba(cells, pal, transparent_zero=True)
    save("hud_items", data, w, h, " 36 16")

    # cursor de selecao (metade de cima do slot): 16x8
    d = dec_by_idx[idx["hud_cursor_up"]]
    cells = [[_tile4(d[t * 32:(t + 1) * 32]) for t in range(2)]]
    data, w, h = _hud_rgba(cells, pal, transparent_zero=True)
    save("hud_cursor", data, w, h)

    with open(os.path.join(engine_dir, "hud.txt"), "w") as f:
        f.write("# HUD do motor: nome largura altura arquivo [frames altura_quadro]\n")
        f.write("\n".join(parts) + "\n")
    print("engine: HUD -> %s" % engine_dir)


# --------------------------------------------------------------------------- level defs
def parse_level_def(idx, d, names):
    p = 0

    def u8():
        nonlocal p
        v = d[p]
        p += 1
        return v

    def u16le():
        nonlocal p
        v = d[p] | (d[p + 1] << 8)
        p += 2
        return v

    def s16le():
        nonlocal p
        v = u16le()
        return v - 0x10000 if v & 0x8000 else v

    r = {"index": idx}
    r["hdr0_10"] = [u8() for _ in range(11)]
    r["next_level"] = u16le()
    r["hdr13_30"] = [u8() for _ in range(18)]
    r["tile_width"], r["tile_height"] = u16le(), u16le()
    r["b35"] = u8()
    r["tilemap"], r["tileset"], r["tiledef"] = u16le(), u16le(), u16le()
    r["bg_width"], r["bg_height"] = u16le(), u16le()
    r["b46"] = u8()
    r["bg"] = u16le()
    r["unk1"], r["unk2"], r["unk3"], r["unk4"] = u16le(), u16le(), u16le(), u16le()
    objs = []
    while True:
        x = s16le()
        if x == -1:
            break
        objs.append([x, s16le(), u16le(), u16le(), u16le(), u16le(), u16le()])
    r["objects"] = objs
    pals = []
    while True:
        fi = u16le()
        if fi == 0xFFFF:
            break
        pals.append({"index": fi, "name": names.get(fi, "?"), "pos": u8()})
    r["palette_fragments"] = pals
    r["color_cycle_mask"] = u16le()
    cc = []
    while True:
        cd = u8()
        if cd == 0:
            break
        f, l = u8(), u8()
        cols = []
        while True:
            c = u16le()
            if c == 0xFFFF:
                break
            cols.append(c)
        cc.append({"count": cd, "first": f, "last": l, "colors": cols})
    r["color_cycles"] = cc
    r["tile_cycle_mask"] = u16le()
    tc = []
    while True:
        cd = u8()
        if cd == 0:
            break
        tc.append({"count": cd, "a": u8(), "b": u8(), "c": u8(), "d": u16le(), "e": u16le()})
    r["tile_cycles"] = tc
    gfx = []
    while True:
        fi = u16le()
        if fi == 0xFFFF:
            break
        gfx.append({"index": fi, "name": names.get(fi, "?"), "unk": u16le(), "bw": u8(), "bh": u8()})
    r["gfx_preloads"] = gfx
    anim = []
    while True:
        fi = u16le()
        if fi == 0xFFFF:
            break
        anim.append({"index": fi, "name": names.get(fi, "?"), "bw": u8(), "bh": u8(), "compressed": u8()})
    r["anim_preloads"] = anim
    r["remaining"] = len(d) - p
    return r


def def_short_name(name):
    n = name
    if n.startswith("level_"):
        n = n[len("level_"):]
    if n.endswith("_defs_alt"):
        n = n[:-len("_defs_alt")] + "_alt"
    elif n.endswith("_defs"):
        n = n[:-len("_defs")]
    return n


def collect_level_defs(dec_by_idx, names):
    defs = collections.OrderedDict()
    for idx in sorted(names):
        name = names[idx]
        if re.search(r"_defs(_alt)?$", name):
            r = parse_level_def(idx, dec_by_idx[idx], names)
            r["name"] = name
            r["short"] = def_short_name(name)
            defs[idx] = r
    return defs


def build_level_palette(fragments, dec_by_idx, names):
    pal = [(255, 0, 255)] * 256
    filled = [False] * 256
    for fr in fragments:
        d = dec_by_idx[fr["index"]]
        pos = fr["pos"]
        for i in range(len(d) // 2):
            if pos + i < 256:
                pal[pos + i] = snes_to_rgb(u16(d, i * 2))
                filled[pos + i] = True
    return pal, filled


def decode_minitiles(raw, bpp):
    ts = 32 if bpp == 4 else 64
    out = []
    for i in range(len(raw) // ts):
        b = raw[i * ts:(i + 1) * ts]
        if bpp == 4:
            out.append(decode_4bpp_tile(b))
        else:
            lo = decode_4bpp_tile(b[:32])
            hi = decode_4bpp_tile(b[32:])
            out.append([[lo[y][x] | (hi[y][x] << 4) for x in range(8)] for y in range(8)])
    return out


def compose_tiles_4bpp(mini, td, pal):
    """Compose 16x16 tiles from 4 8x8 minitiles (tiledef = 4 x u16 per tile)."""
    tiles = []
    fronts = []
    for i in range(len(td) // 8):
        defs = struct.unpack_from("<4H", td, i * 8)
        buf = bytearray(16 * 16 * 4)
        front = 0
        for k, v in enumerate(defs):
            mi = v & 0x3FF
            attr = v >> 10
            pidx = attr & 7
            fh = (attr >> 4) & 1
            fv = (attr >> 5) & 1
            if (attr >> 3) & 1:
                front += 1
            if mi >= len(mini):
                continue
            mt = mini[mi]
            ox, oy = (0, 0) if k == 0 else (8, 0) if k == 1 else (0, 8) if k == 2 else (8, 8)
            base = pidx * 16
            for y in range(8):
                row = mt[7 - y if fv else y]
                for x in range(8):
                    c = row[7 - x if fh else x]
                    if c:
                        r, g, b = pal[base + c]
                        o = ((oy + y) * 16 + (ox + x)) * 4
                        buf[o] = r
                        buf[o + 1] = g
                        buf[o + 2] = b
                        buf[o + 3] = 255
        tiles.append(Image.frombytes("RGBA", (16, 16), bytes(buf)))
        fronts.append(front)
    return tiles, fronts


def tilesheet_png(tiles, path, cols=16, bg=(30, 30, 45, 255)):
    if not tiles:
        return
    tw, th = tiles[0].size
    rows = (len(tiles) + cols - 1) // cols
    sheet = Image.new("RGBA", (cols * tw, rows * th), bg)
    for i, t in enumerate(tiles):
        sheet.alpha_composite(t, ((i % cols) * tw, (i // cols) * th))
    sheet.save(path)


def compose_tiles_indexed_4bpp(mini, td):
    """Compõe tiles 16x16 indexados (índice = subpaleta*16 + cor) a partir de 4 minitiles 8x8.

    Transparência (cor 0) vira índice 0, como na prévia RGBA.
    """
    tiles = []
    for i in range(len(td) // 8):
        defs = struct.unpack_from("<4H", td, i * 8)
        buf = bytearray(16 * 16)
        for k, v in enumerate(defs):
            mi = v & 0x3FF
            attr = v >> 10
            pidx = attr & 7
            fh = (attr >> 4) & 1
            fv = (attr >> 5) & 1
            if mi >= len(mini):
                continue
            mt = mini[mi]
            ox, oy = (0, 0) if k == 0 else (8, 0) if k == 1 else (0, 8) if k == 2 else (8, 8)
            for y in range(8):
                row = mt[7 - y if fv else y]
                for x in range(8):
                    c = row[7 - x if fh else x]
                    buf[(oy + y) * 16 + ox + x] = (pidx * 16 + c) if c else 0
        tiles.append(bytes(buf))
    return tiles


def render_lvm2(data):
    """Renderiza um buffer LVM2 exatamente como o motor -> (w, h, índices)."""
    if data[:4] != b"LVM2":
        raise ValueError("não é LVM2")
    (width, height, tile_px, map_w, map_h, tile_count, ncolors,
     bg_w, bg_h) = struct.unpack_from("<9H", data, 4)
    bpp = data[22]
    off = 24
    off += ncolors * 3
    fg = data[off:off + map_w * map_h * 2]
    off += len(fg)
    bg = data[off:off + bg_w * bg_h * 2]
    off += len(bg)
    tiles = data[off:off + tile_count * tile_px * tile_px]
    ts = tile_px * tile_px
    img = bytearray(width * height)
    if bg_w and bg_h:
        for y in range(map_h):
            for x in range(map_w):
                ti = u16(bg, ((y % bg_h) * bg_w + (x % bg_w)) * 2) & 0x3FF
                if ti >= tile_count:
                    continue
                t = tiles[ti * ts:(ti + 1) * ts]
                for yy in range(tile_px):
                    dst = (y * tile_px + yy) * width + x * tile_px
                    for xx in range(tile_px):
                        c = t[yy * tile_px + xx]
                        if c:
                            img[dst + xx] = c
    for y in range(map_h):
        for x in range(map_w):
            v = u16(fg, (y * map_w + x) * 2)
            ti = v & 0x3FF
            if ti >= tile_count:
                continue
            fh = (v >> 14) & 1 if bpp == 8 else 0
            fv = (v >> 15) & 1 if bpp == 8 else 0
            t = tiles[ti * ts:(ti + 1) * ts]
            for yy in range(tile_px):
                sy = tile_px - 1 - yy if fv else yy
                dst = (y * tile_px + yy) * width + x * tile_px
                for xx in range(tile_px):
                    sx = tile_px - 1 - xx if fh else xx
                    c = t[sy * tile_px + sx]
                    if c:
                        img[dst + xx] = c
    return width, height, bytes(img)


def write_engine_level(engine_dir, di, short, tiles, bpp, tile_px, tilemap, map_w, map_h,
                       bgmap, bg_w, bg_h, pal, preview, objects):
    """Grava o nível no formato LVM2 do motor e valida contra a prévia.

    Layout (little-endian):
        'LVM2' u16 largura u16 altura u16 tile_px u16 map_w u16 map_h
        u16 tile_count u16 ncolors u16 bg_w u16 bg_h u8 bpp u8 reservado
        paleta (ncolors*3)
        tilemap fg (map_w*map_h*2)
        tilemap bg (bg_w*bg_h*2, se bg_w)
        tiles (tile_count*tile_px*tile_px)
        u16 nº de objetos + por objeto: i16 x, i16 y, u16 w, u16 h,
                                       u16 f5, u16 f6, u16 f7
    """
    colors = list(pal[:256]) + [(0, 0, 0)] * max(0, 256 - len(pal))
    ncolors = len(colors)
    width = map_w * tile_px
    height = map_h * tile_px
    blob = bytearray()
    blob += b"LVM2" + struct.pack("<9H", width, height, tile_px, map_w, map_h,
                                  len(tiles), ncolors, bg_w or 0, bg_h or 0)
    blob += struct.pack("<BB", bpp, 0)
    blob += bytes(v for c in colors for v in c)
    blob += tilemap[:map_w * map_h * 2]
    if bgmap is not None:
        blob += bgmap[:bg_w * bg_h * 2]
    for t in tiles:
        blob += t
    blob += struct.pack("<H", len(objects))
    for o in objects:
        blob += struct.pack("<hhHHHHH", o[0], o[1], o[2], o[3], o[4], o[5], o[6])
    path = os.path.join(engine_dir, "levels", "%03d_%s.lvm2" % (di, short))
    with open(path, "wb") as f:
        f.write(blob)
    # validação: renderiza o LVM2 e compara com a prévia (indexada pela mesma paleta)
    w, h, idx = render_lvm2(bytes(blob))
    pal_img = Image.new("P", (1, 1))
    pal_img.putpalette([v for c in colors for v in c])
    expected = preview.convert("RGB").quantize(palette=pal_img, dither=Image.Dither.NONE).tobytes()
    exact = expected == idx
    diff = 0 if exact else sum(1 for a, b in zip(expected, idx) if a != b)
    return {"index": di, "short": short, "file": os.path.basename(path),
            "width": w, "height": h, "exact_colors": exact, "diff_pixels": diff}


def step_engine_font(dec_by_idx):
    """Exporta a fonte (asset 1, glifos 8x8 2bpp) como RGBA para o motor.

    Formato LFT2: 'LFT2' + u16 l + u16 a + u16 n + n glifos 8x8 RGBA em tira
    horizontal. O índice do glifo é o próprio código do caractere usado nos
    textos do jogo.
    """
    raw = dec_by_idx[1]
    count = len(raw) // 16
    engine_dir = os.path.join(os.path.dirname(os.path.abspath(OUT)), "engine_assets")
    os.makedirs(engine_dir, exist_ok=True)
    width = count * 8
    pixels = bytearray(width * 8 * 4)
    for t in range(count):
        b = raw[t * 16:(t + 1) * 16]
        for y in range(8):
            p0, p1 = b[y * 2], b[y * 2 + 1]
            for x in range(8):
                bit = 7 - x
                v = ((p0 >> bit) & 1) | (((p1 >> bit) & 1) << 1)
                if v in (1, 2):  # 1/2 = tinta (sombra/preenchimento), 3 = fundo, 0 = vazio
                    o = (y * width + t * 8 + x) * 4
                    shade = 255 if v == 2 else 170
                    pixels[o:o + 4] = bytes((shade, shade, shade, 255))
    path = os.path.join(engine_dir, "font.lft2")
    with open(path, "wb") as f:
        f.write(b"LFT2" + struct.pack("<HHHH", 8, 8, count, 0) + bytes(pixels))
    print("engine: fonte %d glifos -> %s" % (count, path))


def step_levels(dec_by_idx, names):
    outroot = os.path.join(OUT, "levels")
    os.makedirs(outroot, exist_ok=True)
    engine_dir = os.path.join(os.path.dirname(os.path.abspath(OUT)), "engine_assets")
    os.makedirs(os.path.join(engine_dir, "levels"), exist_ok=True)
    engine_index = []
    defs = collect_level_defs(dec_by_idx, names)
    palettes_out = {}
    index = []
    for di, r in defs.items():
        pal, filled = build_level_palette(r["palette_fragments"], dec_by_idx, names)
        palettes_out[di] = pal
        short = r["short"]
        ldir = os.path.join(outroot, "%03d_%s" % (di, short))
        os.makedirs(ldir, exist_ok=True)
        tw, th = r["tile_width"], r["tile_height"]
        tileset = dec_by_idx[r["tileset"]]
        tm = dec_by_idx[r["tilemap"]]
        eight = r["tiledef"] == 0xFFFF
        if eight:
            bpp = 8
            mini = decode_minitiles(tileset, 8)
            tiles, fronts = mini, []
            tile_px = 8
            mw, mh = tw * 2, th * 2
            tile_imgs = []
            for mt in mini:
                buf = bytearray(8 * 8 * 4)
                for y in range(8):
                    for x in range(8):
                        c = mt[y][x]
                        if c:
                            cr, cg, cb = pal[c] if c < len(pal) else (255, 0, 255)
                            o = (y * 8 + x) * 4
                            buf[o], buf[o + 1], buf[o + 2], buf[o + 3] = cr, cg, cb, 255
                tile_imgs.append(Image.frombytes("RGBA", (8, 8), bytes(buf)))
        else:
            bpp = 4
            mini = decode_minitiles(tileset, 4)
            tiles, fronts = compose_tiles_4bpp(mini, dec_by_idx[r["tiledef"]], pal)
            tile_px = 16
            mw, mh = tw, th
            tile_imgs = tiles
        pw, ph = mw * tile_px, mh * tile_px
        # --- foreground
        fg = Image.new("RGBA", (pw, ph), (0, 0, 0, 0))
        max_used = 0
        oob = 0
        high_attr = 0
        if eight:
            buf = bytearray(pw * ph * 4)
            for y in range(mh):
                for x in range(mw):
                    v = u16(tm, (y * mw + x) * 2)
                    if v >> 10:
                        high_attr += 1
                    mi = v & 0x3FF
                    fh = (v >> 14) & 1
                    fv = (v >> 15) & 1
                    max_used = max(max_used, mi)
                    if mi >= len(tiles):
                        oob += 1
                        continue
                    mt = tiles[mi]
                    for yy in range(8):
                        row = mt[7 - yy if fv else yy]
                        for xx in range(8):
                            c = row[7 - xx if fh else xx]
                            if c:
                                o = ((y * 8 + yy) * pw + (x * 8 + xx)) * 4
                                cr, cg, cb = pal[c] if c < 256 else (255, 0, 255)
                                buf[o], buf[o + 1], buf[o + 2], buf[o + 3] = cr, cg, cb, 255
            fg = Image.frombytes("RGBA", (pw, ph), bytes(buf))
            used_tiles = None
        else:
            used = set()
            for y in range(mh):
                for x in range(mw):
                    v = u16(tm, (y * mw + x) * 2)
                    if v >> 10:
                        high_attr += 1
                    ti = v & 0x3FF
                    max_used = max(max_used, ti)
                    if ti < len(tiles):
                        used.add(ti)
                        fg.alpha_composite(tiles[ti], (x * 16, y * 16))
                    else:
                        oob += 1
            used_tiles = len(used)
        # --- background
        bg = Image.new("RGBA", (pw, ph), (0, 0, 0, 0))
        has_bg = r["bg"] != 0xFFFF and r["bg_width"] > 0 and r["bg_height"] > 0
        if has_bg:
            bgm = dec_by_idx[r["bg"]]
            bgw, bgh = r["bg_width"], r["bg_height"]
            if eight:
                buf = bytearray(pw * ph * 4)
                for y in range(mh):
                    for x in range(mw):
                        v = u16(bgm, ((y % bgh) * bgw + (x % bgw)) * 2)
                        mi = v & 0x3FF
                        if mi >= len(tiles):
                            continue
                        mt = tiles[mi]
                        for yy in range(8):
                            row = mt[yy]
                            for xx in range(8):
                                c = row[xx]
                                if c:
                                    o = ((y * 8 + yy) * pw + (x * 8 + xx)) * 4
                                    cr, cg, cb = pal[c] if c < 256 else (255, 0, 255)
                                    buf[o], buf[o + 1], buf[o + 2], buf[o + 3] = cr, cg, cb, 255
                bg = Image.frombytes("RGBA", (pw, ph), bytes(buf))
            else:
                for y in range(mh):
                    for x in range(mw):
                        bv = u16(bgm, ((y % bgh) * bgw + (x % bgw)) * 2)
                        bi = bv & 0x3FF
                        if bi < len(tiles):
                            bg.alpha_composite(tiles[bi], (x * 16, y * 16))
                # note: bg tilemap may use its own attribute bits (flip/palette); raw index kept
        preview = Image.new("RGBA", (pw, ph), (0, 0, 0, 255))
        preview.alpha_composite(bg)
        preview.alpha_composite(fg)
        preview.convert("RGB").save(os.path.join(ldir, "preview.png"))
        if eight:
            tiles_idx = [bytes(mt[y][x] for y in range(8) for x in range(8)) for mt in mini]
        else:
            tiles_idx = compose_tiles_indexed_4bpp(mini, dec_by_idx[r["tiledef"]])
        engine_index.append(write_engine_level(
            engine_dir, di, short, tiles_idx, bpp, tile_px,
            tm, mw, mh, bgm if has_bg else None,
            r["bg_width"] if has_bg else 0, r["bg_height"] if has_bg else 0,
            pal, preview, r["objects"]))
        engine_index[-1]["next"] = r["next_level"]
        fg.save(os.path.join(ldir, "fg.png"))
        if has_bg:
            bg.save(os.path.join(ldir, "bg.png"))
            open(os.path.join(ldir, "bgmap.bin"), "wb").write(bgm)
        tilesheet_png(tile_imgs, os.path.join(ldir, "tiles.png"))
        open(os.path.join(ldir, "tilemap.bin"), "wb").write(tm)
        words = []
        for c in pal:
            r5 = round(c[0] * 31 / 255)
            g5 = round(c[1] * 31 / 255)
            b5 = round(c[2] * 31 / 255)
            words.append(r5 | (g5 << 5) | (b5 << 10))
        write_jasc_pal(os.path.join(ldir, "palette.pal"), "level_%03d" % di, words)
        meta = {
            "index": di, "name": r["name"], "short": short,
            "music": r["hdr0_10"][5], "hdr0_10": r["hdr0_10"],
            "next_level": r["next_level"],
            "next_level_name": names.get(r["next_level"], None),
            "hdr13_30": r["hdr13_30"],
            "bpp": bpp, "tile_px": tile_px,
            "map_tiles": [mw, mh], "pixel_size": [pw, ph],
            "tile_width_raw": tw, "tile_height_raw": th, "b35": r["b35"],
            "tilemap": {"index": r["tilemap"], "name": names.get(r["tilemap"])},
            "tileset": {"index": r["tileset"], "name": names.get(r["tileset"])},
            "tiledef": (None if eight else {"index": r["tiledef"], "name": names.get(r["tiledef"])}),
            "bg": None if not has_bg else {"index": r["bg"], "name": names.get(r["bg"]),
                                           "width": r["bg_width"], "height": r["bg_height"]},
            "b46": r["b46"],
            "unk1_4": [r["unk1"], r["unk2"], r["unk3"], r["unk4"]],
            "palette_fragments": r["palette_fragments"],
            "objects": r["objects"],
            "color_cycles": r["color_cycles"],
            "tile_cycles": r["tile_cycles"],
            "gfx_preloads": r["gfx_preloads"],
            "anim_preloads": r["anim_preloads"],
            "stats": {"tiles_total": len(tiles), "minitiles_total": len(mini),
                      "tiles_used": used_tiles, "max_tile_index_used": max_used,
                      "oob_tiles": oob, "tilemap_high_attr": high_attr},
        }
        json.dump(meta, open(os.path.join(ldir, "meta.json"), "w"), indent=1)
        index.append({"index": di, "short": short, "name": r["name"], "dir": os.path.basename(ldir),
                      "bpp": bpp, "pixel_size": [pw, ph], "map_tiles": [mw, mh],
                      "has_bg": has_bg, "objects": len(r["objects"]),
                      "gfx": len(r["gfx_preloads"]), "anim": len(r["anim_preloads"]),
                      "music": r["hdr0_10"][5], "next_level": r["next_level"]})
        print("level %3d %-32s %dx%d %dbpp tiles=%d used=%s oob=%d attrHi=%d bg=%s objs=%d" % (
            di, short, pw, ph, bpp, len(tiles),
            ("-" if used_tiles is None else used_tiles), oob, high_attr, has_bg, len(r["objects"])))
    json.dump({"count": len(index), "levels": index},
              open(os.path.join(outroot, "index.json"), "w"), indent=1)
    with open(os.path.join(engine_dir, "levels.txt"), "w", encoding="ascii") as f:
        f.write("# id\tshort\tname\tfile\twidth\theight\tnext\n")
        for e in engine_index:
            f.write("%d\t%s\t%s\tlevels/%s\t%d\t%d\t%d\n" % (
                e["index"], e["short"], e["short"], e["file"], e["width"], e["height"],
                e.get("next", -1)))
    print("levels: %d -> %s" % (len(index), outroot))
    print("engine: %d níveis -> %s" % (len(engine_index), engine_dir))
    return defs, palettes_out


# --------------------------------------------------------------------------- gfx / anim assets
GFX_DIM_OVERRIDES = {
    173: (4, 2),   # platform_wood: 256 B = 8 tiles (def says 4x4 by mistake)
    187: (6, 2),   # projectile_banana: 384 B = 12 tiles, not listed in any def
}

# literal preview palettes derived from the reference sheets (index -> SNES RGB555)
GFX_LITERAL_PALS = {
    # npc_connor: greens from "Miscellaneous - NPCs.png" (the ROM palette d17_w5 is blue;
    # the sheet's exact green ramp is not present in any ROM palette, so it is stored literally)
    "connor_ref": {
        1: (4, 6, 0), 2: (6, 7, 5), 3: (1, 13, 0), 4: (7, 19, 7), 5: (4, 20, 3),
        6: (15, 31, 0), 7: (1, 14, 4), 8: (1, 25, 7), 9: (12, 31, 0), 10: (19, 30, 11),
        11: (4, 16, 3), 13: (0, 10, 0), 14: (19, 31, 2), 15: (10, 21, 6),
    },
    # anim_zap_w5: colors of the lightning bolt in "Level Objects and Hazards.png"
    "zap_w5_ref": {
        10: (29, 29, 29), 11: (0, 14, 31), 13: (0, 4, 28), 15: (0, 0, 22),
    },
}


# curated preview palettes: idx -> ("pal", palette_name) or ("def", def_idx, slot) or ("lit", name)
GFX_CURATED_PAL = {
    # --- enemies world 1 (Transylvania)
    201: ("pal", "palette_sprite_w1_enemy"),
    202: ("pal", "palette_sprite_w1_enemy"),
    205: ("pal", "palette_sprite_w1_enemy"),
    207: ("pal", "palette_sprite_w1_enemy"),
    # --- enemies world 2 (Dark Ages)
    209: ("def", 47, 13),
    211: ("def", 47, 13),
    213: ("def", 47, 13),
    # --- enemies world 3 (Smugglers Cove)
    203: ("def", 63, 12),
    204: ("def", 63, 12),
    219: ("def", 63, 12),
    221: ("def", 63, 12),
    224: ("def", 63, 12),
    307: ("def", 63, 12),
    # --- enemies world 4 (Amazon)
    225: ("def", 79, 9),
    227: ("def", 79, 9),
    229: ("def", 79, 9),
    # --- enemies world 5 (Future)
    230: ("pal", "palette_sprite_w5_xeno"),
    232: ("pal", "palette_sprite_w5_xeno"),
    326: ("pal", "palette_sprite_w5_xeno"),
    296: ("pal", "palette_sprite_tomator"),
    # --- NPCs (exact palette slots verified color-by-color against the NPCs sheet)
    278: ("pal", "palette_sprite_w1_enemy"),      # witch
    279: ("def", 47, 13),                          # mage (blue/white)
    280: ("def", 63, 12),                          # gypsy
    281: ("def", 79, 13),                          # shaman
    282: ("lit", "connor_ref"),                    # connor (green ramp from ref sheet)
    283: ("def", 95, 13),                          # kid
    292: ("def", 28, 10),                          # time machine
    # --- character frame assets (also exported in snes_assets/sprites/)
    112: ("pal", "palette_sprite_erik"),
    113: ("pal", "palette_sprite_erik"),
    114: ("pal", "palette_sprite_baelog"),
    115: ("pal", "palette_sprite_baelog"),
    116: ("pal", "palette_sprite_fang"),
    117: ("pal", "palette_sprite_fang"),
    118: ("pal", "palette_sprite_scorch"),
    119: ("pal", "palette_sprite_scorch"),
    120: ("pal", "palette_sprite_olaf"),
    121: ("pal", "palette_sprite_olaf"),
    # --- world special items
    149: ("def", 30, 12),                          # items_specials_w1
    158: ("def", 47, 13),                          # items_specials_w2
    160: ("def", 63, 12),                          # items_specials_w3
    172: ("def", 79, 13),                          # items_specials_w4
    196: ("def", 95, 12),                          # items_specials_w5
    # --- menu / cutscene
    136: ("def", 245, 8),
    258: ("def", 245, 8),
    259: ("def", 239, 8),   # logo_gameover_a
    260: ("def", 239, 9),   # unk 8x4
    262: ("def", 239, 10),  # continue_valkyrie
    302: ("def", 245, 1),   # logo_lv2_a (subpalette 1 of 96-col fragment at 16..111)
    303: ("def", 245, 2),   # logo_lv2_b
    315: ("def", 314, 8),   # cutscene_screens
    316: ("def", 314, 13),  # cutscene_fist
    333: ("def", 332, 9),   # cutscene_lolipop
}

# assets whose frames cycle through several subpalettes of a level palette:
# idx -> (def_idx, [slots per frame cycling])
GFX_PER_FRAME_SLOTS = {
    241: (239, [8, 9, 10, 11, 12, 13, 14, 15]),   # continue_chars: 8 subpalettes x 4 frames
}

GFX_EXTRAS = [
    # (index, bw, bh, palette ref; subpalette slots chosen by matching colors in level sheets)
    (293, 4, 4, ("def", 63, 4)),    # anim_water_w3 (DRNK: deep blue slot 4)
    (294, 4, 4, ("def", 47, 2)),    # anim_water_w2 (K4RN: blue slot 2)
    (295, 4, 4, ("def", 28, 2)),    # anim_water_w1 (T1M3/SW1M: blue slot 2)
    (298, 4, 4, ("def", 79, 2)),    # anim_water_w4 (D4RK: blue slot 2)
    (299, 4, 4, ("def", 95, 4)),    # anim_water_w5 (SHCK: blue slot 4)
    (300, 6, 5, ("def", 63, 5)),    # anim_burning_rope_w3 (fire gradient slot 5)
    (304, 4, 2, ("lit", "zap_w5_ref")),  # anim_zap_w5 (lightning colors from ref sheet)
]


def gfx_category(idx, name):
    if name.startswith("enemy_"):
        return "enemies"
    if name.startswith("npc_"):
        return "npcs"
    if name.startswith(("logo_", "continue_", "cutscene_")) or name in ("cursor_password",):
        return "menus_cutscenes"
    if name.startswith(("items_", "item_", "door_", "platform_", "obstacle_", "projectile_",
                        "interact_", "tile_", "push_block", "bomb", "gas", "bounce_bone",
                        "dunno_", "fart", "baelog_hand", "bubbles", "cursor_")):
        return "objects"
    return "misc"


def resolve_pal16(ref, def_palettes, palettes_words):
    if ref is None:
        return None, "default"
    kind = ref[0]
    if kind == "pal":
        words = palettes_words[ref[1]]
        return pal_to_rgb(words)[:16], ref[1].replace("palette_", "")
    if kind == "def":
        _, di, slot = ref
        pal = def_palettes[di]
        return pal[slot * 16:slot * 16 + 16], "def%d_s%d" % (di, slot)
    if kind == "lit":
        pal = [(0, 0, 0)] * 16
        for k, c5 in GFX_LITERAL_PALS[ref[1]].items():
            pal[k] = snes_to_rgb(c5[0] | (c5[1] << 5) | (c5[2] << 10))
        return pal, "lit_%s" % ref[1]
    raise ValueError(ref)


def load_asset_frames(raw, bw, bh, bpp):
    """Split raw data into frames of bw*bh tiles -> list of RGBA-index grids bytes (bw*8 x bh*8)."""
    ts = 32 if bpp == 4 else 64
    fs = bw * bh * ts
    frames = []
    for off in range(0, len(raw) - fs + 1, fs):
        px = bytearray(bw * 8 * bh * 8)
        for t in range(bw * bh):
            b = raw[off + t * ts: off + (t + 1) * ts]
            if bpp == 4:
                tile = decode_4bpp_tile(b)
            else:
                lo = decode_4bpp_tile(b[:32])
                hi = decode_4bpp_tile(b[32:])
                tile = [[lo[y][x] | (hi[y][x] << 4) for x in range(8)] for y in range(8)]
            tx, ty = (t % bw) * 8, (t // bw) * 8
            for y in range(8):
                row = tile[y]
                base = (ty + y) * (bw * 8) + tx
                px[base:base + 8] = bytes(row)
        frames.append((bytes(px), bw * 8, bh * 8))
    return frames


def colorize_frame(px, w, h, pal16):
    buf = bytearray(w * h * 4)
    for i, v in enumerate(px):
        if v:
            r, g, b = pal16[v] if v < len(pal16) else (255, 0, 255)
            o = i * 4
            buf[o], buf[o + 1], buf[o + 2], buf[o + 3] = r, g, b, 255
    return Image.frombytes("RGBA", (w, h), bytes(buf))


def step_gfx(dec_by_idx, names, defs, def_palettes, palettes_words):
    outroot = os.path.join(OUT, "gfx")
    os.makedirs(outroot, exist_ok=True)
    # ---- catalog from preloads
    catalog = collections.OrderedDict()
    for di, r in defs.items():
        for g in r["gfx_preloads"]:
            e = catalog.setdefault(g["index"], {"dims": set(), "defs": []})
            e["dims"].add((g["bw"], g["bh"]))
            if di not in e["defs"]:
                e["defs"].append(di)
        for a in r["anim_preloads"]:
            e = catalog.setdefault(a["index"], {"dims": set(), "defs": []})
            e["dims"].add((a["bw"], a["bh"]))
            if di not in e["defs"]:
                e["defs"].append(di)
    entries = []
    for idx in sorted(catalog):
        e = catalog[idx]
        name = names.get(idx, "unk")
        raw = dec_by_idx[idx]
        if idx in GFX_DIM_OVERRIDES:
            bw, bh = GFX_DIM_OVERRIDES[idx]
        else:
            valid = []
            for cw, ch in sorted(e["dims"]):
                if raw and len(raw) % (cw * ch * 32) == 0:
                    valid.append((cw, ch))
            if not valid:
                print("  WARN no valid dims for %d %s len=%d dims=%s" % (idx, name, len(raw), sorted(e["dims"])))
                continue
            bw, bh = valid[0]
        bpp = 4
        if len(raw) % (bw * bh * 32) != 0:
            bpp = 8
        if len(raw) % (bw * bh * (32 if bpp == 4 else 64)) != 0:
            print("  WARN size mismatch %d %s" % (idx, name))
            continue
        entries.append({"index": idx, "name": name, "bw": bw, "bh": bh, "bpp": bpp,
                        "frames": len(raw) // (bw * bh * (32 if bpp == 4 else 64)),
                        "defs": e["defs"]})
    for idx, bw, bh, ref in GFX_EXTRAS:
        raw = dec_by_idx[idx]
        entries.append({"index": idx, "name": names.get(idx, "unk"), "bw": bw, "bh": bh, "bpp": 4,
                        "frames": len(raw) // (bw * bh * 32), "defs": [], "extra_pal": ref})
    entries.sort(key=lambda x: x["index"])

    cats = collections.OrderedDict()
    summary = []
    for e in entries:
        idx, name = e["index"], e["name"]
        raw = dec_by_idx[idx]
        bw, bh = e["bw"], e["bh"]
        if "extra_pal" in e:
            ref = e["extra_pal"]
        elif idx in GFX_CURATED_PAL:
            ref = GFX_CURATED_PAL[idx]
        elif e["defs"]:
            ref = ("def", e["defs"][0], 10)
        else:
            ref = None
        pal16, pal_label = resolve_pal16(ref, def_palettes, palettes_words)
        if pal16 is None:
            pal16 = [(255, 0, 255)] * 16
            pal_label = "none"
        frames_px = load_asset_frames(raw, bw, bh, e["bpp"])
        e["frames"] = len(frames_px)
        fw, fh = bw * 8, bh * 8
        per_frame_pal = None
        per_frame_slots = None
        if idx in GFX_PER_FRAME_SLOTS:
            pdi, pslots = GFX_PER_FRAME_SLOTS[idx]
            per_frame_pal = [def_palettes[pdi][s * 16:s * 16 + 16] for s in pslots]
            per_frame_slots = {"def": pdi, "slots": pslots}
        frames = []
        for i, (px, w, h) in enumerate(frames_px):
            fp = per_frame_pal[i % len(per_frame_pal)] if per_frame_pal else pal16
            frames.append(colorize_frame(px, w, h, fp))
        e["palette_ref"] = list(ref) if ref else None
        e["palette_label"] = pal_label
        e["palette_rgb"] = [list(c) for c in pal16]
        # per-asset dir
        adir = os.path.join(outroot, "%03d_%s" % (idx, name))
        os.makedirs(adir, exist_ok=True)
        # frames.png (native grid, RGBA)
        cols = min(len(frames), 8)
        rows = (len(frames) + cols - 1) // cols
        fgimg = Image.new("RGBA", (cols * fw, rows * fh), (0, 0, 0, 0))
        for i, im in enumerate(frames):
            fgimg.paste(im, ((i % cols) * fw, (i // cols) * fh))
        fgimg.save(os.path.join(adir, "frames.png"))
        # sheet.png (2x, labelled, dark bg)
        scale = 2
        lab_h = 14
        cw, ch = fw * scale + 4, fh * scale + 4
        sw = cols * cw
        sh = rows * ch + lab_h
        sheet = Image.new("RGB", (sw, sh), (22, 22, 34))
        dr = ImageDraw.Draw(sheet)
        dr.text((2, 1), "%03d %s %dx%d %df %s" % (idx, name, fw, fh, len(frames), pal_label), fill=(255, 235, 80))
        for i, im in enumerate(frames):
            big = im.resize((fw * scale, fh * scale), Image.NEAREST)
            bgc = Image.new("RGB", big.size, (22, 22, 34))
            bgc.paste(big, (0, 0), big)
            sheet.paste(bgc, ((i % cols) * cw + 2, lab_h + (i // cols) * ch + 2))
        sheet.save(os.path.join(adir, "sheet.png"))
        meta = {"index": idx, "name": name, "tile_dims": [bw, bh], "bpp": e["bpp"],
                "frame_px": [fw, fh], "frame_bytes": bw * bh * (32 if e["bpp"] == 4 else 64),
                "frame_count": len(frames), "data_size": len(raw),
                "used_in_defs": e["defs"], "preview_palette": pal_label,
                "preview_palette_ref": e["palette_ref"], "preview_palette_rgb": e["palette_rgb"],
                "per_frame_slots": per_frame_slots}
        json.dump(meta, open(os.path.join(adir, "meta.json"), "w"), indent=1)
        summary.append(meta)
        if "extra_pal" in e:
            cat = "animations"
        else:
            cat = gfx_category(idx, name)
        cats.setdefault(cat, []).append((e, frames, pal_label))

    # ---- category contact sheets
    for cat, items in cats.items():
        rows_im = []
        for e, frames, pal_label in items:
            fw, fh = e["bw"] * 8, e["bh"] * 8
            scale = 2
            lab_w = 190
            lab_h = 14
            cols = min(len(frames), 8)
            rows = (len(frames) + cols - 1) // cols
            cw, ch = fw * scale + 4, fh * scale + 4
            im = Image.new("RGB", (lab_w + cols * cw, lab_h + rows * ch), (22, 22, 34))
            dr = ImageDraw.Draw(im)
            dr.text((2, 1), "%03d %s" % (e["index"], e["name"][:22]), fill=(255, 255, 120))
            dr.text((2, 15), "%dx%d f=%d %s" % (fw, fh, len(frames), pal_label[:20]), fill=(170, 200, 255))
            for i, fr in enumerate(frames):
                big = fr.resize((fw * scale, fh * scale), Image.NEAREST)
                bgc = Image.new("RGB", big.size, (22, 22, 34))
                bgc.paste(big, (0, 0), big)
                im.paste(bgc, (lab_w + (i % cols) * cw + 2, lab_h + (i // cols) * ch + 2))
            rows_im.append(im)
        if not rows_im:
            continue
        W = max(r.width for r in rows_im)
        H = sum(r.height for r in rows_im)
        out = Image.new("RGB", (W, H), (10, 10, 16))
        y = 0
        for r in rows_im:
            out.paste(r, (0, y))
            y += r.height
        out.save(os.path.join(outroot, "_contact_%s.png" % cat))
        print("gfx contact %-16s %d assets  %s" % (cat, len(rows_im), out.size))
    json.dump({"count": len(summary), "assets": summary},
              open(os.path.join(outroot, "index.json"), "w"), indent=1)
    print("gfx: %d assets -> %s" % (len(summary), outroot))


# --------------------------------------------------------------------------- main
def main():
    global ROM, OUT, RAW
    ap = argparse.ArgumentParser(
        description="Convert The Lost Vikings 2 (SNES, USA) assets into PNG/JSON.",
        epilog="Steps: levels, gfx, sprites, text, hud (default: all). Output defaults to <repo>/build/snes_assets.")
    ap.add_argument("steps", nargs="*", help="subset of: levels gfx sprites text hud")
    ap.add_argument("--rom", default=None, help="path to the USA ROM (default: $LV2_ROM or roms/*.smc)")
    ap.add_argument("--out", default=os.environ.get("LV2_OUT", OUT), help="output directory for converted assets")
    ap.add_argument("--raw", default=None, help="directory for raw .dat dumps (default: <out>/../raw)")
    args = ap.parse_args()
    ROM = lv2_assets.find_rom(args.rom)
    OUT = args.out
    RAW = args.raw or os.path.join(os.path.dirname(os.path.abspath(OUT)), "raw")
    only = set(a.lower() for a in args.steps)
    os.makedirs(OUT, exist_ok=True)
    os.makedirs(RAW, exist_ok=True)
    step_extract(ROM, RAW)
    assets, manifest, by_index = step_decompress({}, _files_from_raw(RAW))
    names = {m["index"]: m["name"] for m in manifest}
    # keyed by index: several assets share the same name (e.g. "unk"), so never key by name
    dec_by_idx = {}
    for m in manifest:
        path = os.path.join(OUT, "decompressed", "%03d_%s.bin" % (m["index"], m["name"]))
        dec_by_idx[m["index"]] = open(path, "rb").read()
    palettes = step_palettes(assets, manifest)
    step_engine_font(dec_by_idx)
    defs = def_palettes = None
    if not only or "levels" in only or "gfx" in only:
        defs, def_palettes = step_levels(dec_by_idx, names)
    if not only or "gfx" in only:
        step_gfx(dec_by_idx, names, defs, def_palettes, palettes)
    if not only or "sprites" in only:
        step_character_frames(assets, palettes, by_index)
    if not only or "text" in only:
        step_texts()
    if not only or "hud" in only:
        step_engine_hud(dec_by_idx, names)


def _files_from_raw(raw_dir):
    files = {}
    for f in sorted(glob.glob(os.path.join(raw_dir, "*.dat"))):
        base = os.path.basename(f)[:-4]
        idx_s, name = base.split("_", 1)
        files[int(idx_s)] = (name, f)
    return files


if __name__ == "__main__":
    main()
