#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Exporta sprites de entidades (kind -> asset) para o motor.

Usa o catálogo de evidências `build/analysis/kind_assets.csv` e só aceita
associações fortes: coocorrência de 100% com lift >= 4 e pelo menos
2 níveis sustentando o asset.

Saída em build/engine_assets/entities:
  <kind>.rgba    quadro 0 do asset em RGBA cru
  entities.txt   <kind>\t<arquivo>\t<largura>\t<altura>
"""
import csv
import glob
import json
import os
import struct

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ANALYSIS = os.path.join(ROOT, "build", "analysis", "kind_assets.csv")
GFX = os.path.join(ROOT, "build", "snes_assets", "gfx")
OUT = os.path.join(ROOT, "build", "engine_assets", "entities")

MIN_LIFT = 4.0
MIN_LEVELS = 2

# Heuristica de papel pelo nome do asset grafico associado ao kind.
ROLE_PREFIXES = (
    ("item", "item"), ("door", "door"), ("npc", "npc"), ("enemy", "enemy"),
    ("interact", "interact"), ("platform", "platform"), ("tile_", "tile"),
    ("push_", "block"), ("bomb", "bomb"), ("projectile", "projectile"),
    ("obstacle", "hazard"), ("frames_", "character"),
)


def role_for(asset):
    for prefix, role in ROLE_PREFIXES:
        if asset.startswith(prefix):
            return role
    return "other"


def main():
    os.makedirs(OUT, exist_ok=True)
    best = {}
    for row in csv.DictReader(open(ANALYSIS, encoding="utf-8")):
        kind = int(row["kind"])
        pct = float(row["pct_given_kind"])
        lift = float(row["lift"])
        levels = int(row["levels_with_asset"])
        if pct < 100.0 or lift < MIN_LIFT or levels < MIN_LEVELS:
            continue
        cur = best.get(kind)
        if cur is None or (lift, levels) > (cur[1], cur[2]):
            best[kind] = (row["asset"], lift, levels)
    lines = ["# kind\tfile\twidth\theight\trole\tconfidence"]
    exported = 0
    for kind in sorted(best):
        asset, lift, levels = best[kind]
        dirs = glob.glob(os.path.join(GFX, "*_%s" % asset))
        if not dirs:
            continue
        meta_path = os.path.join(dirs[0], "meta.json")
        if not os.path.isfile(meta_path):
            continue
        meta = json.load(open(meta_path, encoding="utf-8"))
        fw, fh = meta["frame_px"]
        img = Image.open(os.path.join(dirs[0], "frames.png")).convert("RGBA")
        frame = img.crop((0, 0, fw, fh))
        name = "%03d.rgba" % kind
        with open(os.path.join(OUT, name), "wb") as f:
            f.write(frame.tobytes())
        lines.append("%d\t%s\t%d\t%d\t%s\thigh" % (kind, name, fw, fh, role_for(asset)))
        exported += 1

    # segunda passada: candidatos visuais de BAIXA CONFIANCA (100% em >= 2 niveis,
    # mas lift baixo). Servem apenas para desenho; o motor nao aplica papel.
    low = {}
    for row in csv.DictReader(open(ANALYSIS, encoding="utf-8")):
        kind = int(row["kind"])
        pct = float(row["pct_given_kind"])
        lift = float(row["lift"])
        levels = int(row["levels_with_asset"])
        if kind in best or kind == 152 or pct < 100.0 or levels < 2:
            continue
        cur = low.get(kind)
        if cur is None or (lift, levels) > (cur[1], cur[2]):
            low[kind] = (row["asset"], lift, levels)
    low_exported = 0
    for kind in sorted(low):
        asset, lift, levels = low[kind]
        dirs = glob.glob(os.path.join(GFX, "*_%s" % asset))
        if not dirs or not os.path.isfile(os.path.join(dirs[0], "meta.json")):
            continue
        meta = json.load(open(os.path.join(dirs[0], "meta.json"), encoding="utf-8"))
        fw, fh = meta["frame_px"]
        img = Image.open(os.path.join(dirs[0], "frames.png")).convert("RGBA")
        frame = img.crop((0, 0, fw, fh))
        name = "%03d.rgba" % kind
        with open(os.path.join(OUT, name), "wb") as f:
            f.write(frame.tobytes())
        lines.append("%d\t%s\t%d\t%d\t%s\tlow" % (kind, name, fw, fh, role_for(asset)))
        low_exported += 1
    print("candidatos de baixa confianca: %d" % low_exported)
    with open(os.path.join(OUT, "entities.txt"), "w", encoding="ascii") as f:
        f.write("\n".join(lines) + "\n")
    print("entidades exportadas: %d (de %d kinds com evidencia forte)" % (exported, len(best)))
    print("manifesto:", os.path.join(OUT, "entities.txt"))


def _decode_4bpp(b):
    px = [[0] * 8 for _ in range(8)]
    lo = [(b[y * 2], b[y * 2 + 1]) for y in range(8)]
    p = 16
    for y in range(8):
        b2, b3 = b[p], b[p + 1]
        p += 2
        for x in range(8):
            bit = 7 - x
            px[y][x] = (((lo[y][0] >> bit) & 1) | (((lo[y][1] >> bit) & 1) << 1)
                        | (((b2 >> bit) & 1) << 2) | (((b3 >> bit) & 1) << 3))
    return px


def _jasc_palette(path):
    pal = []
    for line in open(path, encoding="utf-8", errors="replace"):
        parts = line.split()
        if len(parts) == 3 and all(p.isdigit() for p in parts):
            pal.append(tuple(int(p) for p in parts))
    return pal


def _logo_piece(asset_idx, palette):
    """Decodifica o asset 4bpp usando a subpaleta 0 da paleta do menu."""
    raw_path = os.path.join(ROOT, "build", "snes_assets", "decompressed",
                            glob.glob(os.path.join(ROOT, "build", "snes_assets", "decompressed",
                                                   "%03d_*.bin" % asset_idx))[0].split(os.sep)[-1])
    dirs = glob.glob(os.path.join(GFX, "%03d_*" % asset_idx))
    meta = json.load(open(os.path.join(dirs[0], "meta.json"), encoding="utf-8"))
    fw, fh = meta["frame_px"]
    raw = open(raw_path, "rb").read()
    img = Image.new("RGBA", (fw, fh), (0, 0, 0, 0))
    tiles_x, tiles_y = fw // 8, fh // 8
    for t in range(tiles_x * tiles_y):
        px = _decode_4bpp(raw[t * 32:(t + 1) * 32])
        ox, oy = (t % tiles_x) * 8, (t // tiles_x) * 8
        for y in range(8):
            for x in range(8):
                v = px[y][x]
                if v:
                    img.putpixel((ox + x, oy + y), palette[v] + (255,))
    return img


def _palette_asset(idx):
    path = glob.glob(os.path.join(ROOT, "build", "snes_assets", "decompressed",
                                 "%03d_palette_*.bin" % idx))[0]
    d = open(path, "rb").read()
    colors = []
    for i in range(len(d) // 2):
        w = d[i * 2] | (d[i * 2 + 1] << 8)
        colors.append((((w & 31) * 255 // 31), (((w >> 5) & 31) * 255 // 31),
                       (((w >> 10) & 31) * 255 // 31)))
    return colors


def export_ui():
    """Exporta o logo do LV2 (302+303) e o cursor (136).

    A subpaleta usada e a do asset 226 (slot 0), escolhida por maximizar a
    monotonicidade da rampa de luminancia dos indices usados pelo logo.
    """
    ui_dir = os.path.join(ROOT, "build", "engine_assets", "ui")
    os.makedirs(ui_dir, exist_ok=True)
    lines = ["# name\tfile\twidth\theight"]
    palette = _palette_asset(301)[:16]
    pieces = [_logo_piece(302, palette), _logo_piece(303, palette)]
    logo = Image.new("RGBA", (pieces[0].width + pieces[1].width,
                              max(p.height for p in pieces)), (0, 0, 0, 0))
    logo.alpha_composite(pieces[0], (0, 0))
    logo.alpha_composite(pieces[1], (pieces[0].width, 0))
    with open(os.path.join(ui_dir, "logo.rgba"), "wb") as f:
        f.write(logo.tobytes())
    lines.append("logo\tlogo.rgba\t%d\t%d" % logo.size)
    # cursor martelo
    dirs = glob.glob(os.path.join(GFX, "136_*"))
    if dirs and os.path.isfile(os.path.join(dirs[0], "meta.json")):
        meta = json.load(open(os.path.join(dirs[0], "meta.json"), encoding="utf-8"))
        fw, fh = meta["frame_px"]
        im = Image.open(os.path.join(dirs[0], "frames.png")).convert("RGBA").crop((0, 0, fw, fh))
        with open(os.path.join(ui_dir, "cursor.rgba"), "wb") as f:
            f.write(im.tobytes())
        lines.append("cursor\tcursor.rgba\t%d\t%d" % (fw, fh))
    with open(os.path.join(ui_dir, "ui.txt"), "w", encoding="ascii") as f:
        f.write("\n".join(lines) + "\n")
    print("UI exportada:", ", ".join(l.split("\t")[0] for l in lines[1:]))


if __name__ == "__main__":
    main()
    export_ui()
