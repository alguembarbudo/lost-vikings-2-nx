#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Desenha a lista de objetos de um nível sobre o preview, colorindo por tipo.

Uso:
    python tools/object_overlay.py 063_w3_a3_drnk
    python tools/object_overlay.py 063_w3_a3_drnk --scale 3 --out build/objects/overlay.png

O registro de objeto tem 7 palavras: x, y (centro), center_x, center_y
(meia-extensão), kind, param1 (tipo da entidade) e param2 (parâmetro).
As caixas são coloridas por param1 e rotuladas com "kind/param1/param2".
"""
import argparse
import hashlib
import json
import os

from PIL import Image, ImageDraw

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LEVELS = os.path.join(REPO, "build", "snes_assets", "levels")


def color_for(value):
    h = hashlib.md5(str(value).encode()).digest()
    return (60 + h[0] % 196, 60 + h[1] % 196, 60 + h[2] % 196)


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("level", help="nome do diretório do nível (ex. 063_w3_a3_drnk)")
    ap.add_argument("--scale", type=int, default=2, help="fator de escala (default 2)")
    ap.add_argument("--out", default=None, help="PNG de saída")
    args = ap.parse_args()

    level_dir = os.path.join(LEVELS, args.level)
    meta = json.load(open(os.path.join(level_dir, "meta.json"), encoding="utf-8"))
    img = Image.open(os.path.join(level_dir, "preview.png")).convert("RGB")
    big = img.resize((img.width * args.scale, img.height * args.scale), Image.NEAREST)
    draw = ImageDraw.Draw(big)
    seen = {}
    for obj in meta["objects"]:
        x, y, cx, cy, kind, param1, param2 = obj
        color = color_for(param1)
        seen.setdefault(param1, color)
        left, top = x - cx, y - cy
        right, bottom = x + cx, y + cy
        if right < 0 or bottom < 0 or left > img.width or top > img.height:
            continue
        draw.rectangle([left * args.scale, top * args.scale,
                        right * args.scale - 1, bottom * args.scale - 1],
                       outline=color, width=2)
        draw.text((max(0, left) * args.scale, max(0, top) * args.scale),
                  "%d/%d/%d" % (kind, param1, param2), fill=color)
    out = args.out or os.path.join(REPO, "build", "objects", args.level + "_objs.png")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    big.save(out)
    print("%s -> %s" % (args.level, out))
    print("param1: %s" % ", ".join("%d" % k for k in sorted(seen)))


if __name__ == "__main__":
    main()
