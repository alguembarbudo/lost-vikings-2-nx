#!/usr/bin/env python3
"""Catalogo visual reproduzivel dos assets extraidos do Lost Vikings 2.

Le apenas diretorios de extracao locais (nunca assets do jogo) e grava um
manifesto JSON legivel por maquina + um resumo Markdown. Nada de ROM, PNG ou
binario do jogo entra no repositorio.

Uso:
  python tools/visual_catalog.py snes \
      --snes build/snes_assets --engine build/engine_assets \
      --json build/catalog_snes.json --md build/catalog_snes.md

O JSON tem IDs estaveis (<origem>.<categoria>.<indice>) para cruzar com o
catalogo DOS depois.
"""
import argparse
import hashlib
import json
import os
import struct
import sys
from pathlib import Path, PurePosixPath, PureWindowsPath

CATALOG_VERSION = 1


# --------------------------------------------------------------------------- helpers
def sha1_short(path, limit=None):
    h = hashlib.sha1()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()[:12]


def load_json(path):
    with open(path, "r", encoding="utf-8") as f:
        return json.load(f)


def png_size(path):
    with open(path, "rb") as f:
        head = f.read(24)
    if (len(head) < 24 or head[:8] != b"\x89PNG\r\n\x1a\n" or
            struct.unpack(">I", head[8:12])[0] != 13 or head[12:16] != b"IHDR"):
        return None
    width, height = struct.unpack(">II", head[16:24])
    if width == 0 or height == 0:
        return None
    return width, height


def rel(root, path):
    return os.path.relpath(path, root).replace("\\", "/")


def safe_asset_path(root, relative):
    """Resolve a manifest path strictly below its asset root on every OS."""
    if not isinstance(relative, str) or not relative:
        raise ValueError(f"empty or non-string asset path: {relative!r}")

    posix_path = PurePosixPath(relative)
    windows_path = PureWindowsPath(relative)
    if (
        not posix_path.parts
        or "\\" in relative
        or posix_path.is_absolute()
        or windows_path.is_absolute()
        or windows_path.drive
        or windows_path.root
        or any(
            ord(char) < 32 or char in '<>:"|?*'
            for part in posix_path.parts
            for char in part
        )
        or any(part.endswith((".", " ")) for part in posix_path.parts)
        or any(
            part.split(".", 1)[0].upper()
            in {"CON", "PRN", "AUX", "NUL",
                *(f"COM{i}" for i in range(1, 10)),
                *(f"LPT{i}" for i in range(1, 10))}
            for part in posix_path.parts
        )
        or ".." in posix_path.parts
        or ".." in windows_path.parts
    ):
        raise ValueError(f"unsafe asset path: {relative!r}")

    try:
        root_path = Path(root).resolve()
        candidate = root_path.joinpath(*posix_path.parts).resolve()
        candidate.relative_to(root_path)
    except (OSError, RuntimeError, ValueError) as exc:
        raise ValueError(f"asset path escapes its root: {relative!r}") from exc
    return str(candidate)


def entry(eid, category, path=None, root=None, fmt=None, status="extracted",
          origin="snes", dims=None, frames=None, sha1=True, **extra):
    e = {"id": eid, "origin": origin, "category": category, "status": status}
    if path is not None:
        e["file"] = rel(root, path) if root else path.replace("\\", "/")
        e["bytes"] = os.path.getsize(path)
        if sha1:
            e["sha1_12"] = sha1_short(path)
    if fmt:
        e["format"] = fmt
    if dims:
        e["dims"] = list(dims)
    if frames is not None:
        e["frames"] = frames
    e.update(extra)
    return e


def classify_raw(name):
    if name.startswith("palette"):
        return "palette"
    if name.startswith(("level_", "tileset_", "tiledef_", "tilemap_")):
        return "level-source"
    if name.startswith(("hud_", "font", "cursor")):
        return "hud-font"
    if name.startswith("frames_"):
        return "character-frames"
    if name.startswith(("gfx_", "anim_", "enemy_", "npc_", "items_", "item_", "logo_",
                        "cutscene_", "continue_", "door_", "platform_", "obstacle_",
                        "projectile_", "interact_", "tile_", "push_block", "bomb",
                        "gas", "bounce_bone", "dunno_", "fart", "baelog_hand",
                        "bubbles")):
        return "gfx-source"
    return "misc"


def parse_lvm2(path):
    with open(path, "rb") as f:
        head = f.read(4 + 9 * 2 + 2)
    if head[:4] != b"LVM2" or len(head) < 24:
        return None
    vals = struct.unpack("<9H", head[4:22])
    return {"dims": (vals[0], vals[1]), "tile_px": vals[2], "map_tiles": (vals[3], vals[4]),
            "tiles": vals[5], "colors": vals[6], "bg_tiles": (vals[7], vals[8]),
            "bpp": head[22]}


def parse_lsp2(path):
    with open(path, "rb") as f:
        head = f.read(12)
    if head[:4] != b"LSP2" or len(head) < 12:
        return None
    fw, fh, fc = struct.unpack("<3H", head[4:10])
    return {"dims": (fw, fh * fc), "frame_dims": (fw, fh), "frames": fc}


def parse_lft2(path):
    with open(path, "rb") as f:
        head = f.read(12)
    if head[:4] != b"LFT2" or len(head) < 12:
        return None
    gw, gh, count, _ = struct.unpack("<4H", head[4:12])
    return {"dims": (gw * count, gh), "frames": count}


def parse_txt2(path):
    with open(path, "rb") as f:
        head = f.read(6)
    if head[:4] != b"TXT2" or len(head) < 6:
        return None
    return {"frames": struct.unpack("<H", head[4:6])[0]}


# --------------------------------------------------------------------------- SNES
def snes_catalog(snes, engine):
    entries = []
    summary = {}

    def add(e):
        entries.append(e)
        summary[e["category"]] = summary.get(e["category"], 0) + 1

    # 1. assets descomprimidos da ROM
    dec = os.path.join(snes, "decompressed")
    if os.path.isdir(dec):
        for fn in sorted(os.listdir(dec)):
            if not fn.endswith(".bin"):
                continue
            idx_s, name = fn[:-4].split("_", 1)
            path = os.path.join(dec, fn)
            add(entry("snes.raw.%03d" % int(idx_s), "raw/" + classify_raw(name),
                      path, dec, "snes-decompressed", "extracted",
                      asset_index=int(idx_s), asset_name=name))

    # 2. graficos convertidos (gfx/index.json e a fonte das dimensoes)
    gfx_json = os.path.join(snes, "gfx", "index.json")
    if os.path.isfile(gfx_json):
        data = load_json(gfx_json)
        for a in data.get("assets", []):
            add(entry("snes.gfx.%03d" % a["index"], "gfx", fmt="%dbpp" % a.get("bpp", 4),
                      status="converted", dims=a.get("frame_px"),
                      frames=a.get("frame_count"), asset_name=a.get("name"),
                      palette=a.get("preview_palette"),
                      used_in_levels=len(a.get("used_in_defs", []))))

    # 3. niveis convertidos
    lv_json = os.path.join(snes, "levels", "index.json")
    if os.path.isfile(lv_json):
        data = load_json(lv_json)
        for l in data.get("levels", []):
            ldir = safe_asset_path(os.path.join(snes, "levels"), l["dir"])
            prev = os.path.join(ldir, "preview.png")
            has_prev = os.path.isfile(prev)
            add(entry("snes.level.%03d" % l["index"], "level",
                      prev if has_prev else None, snes,
                      fmt="%dbpp" % l.get("bpp", 4),
                      status="validated" if l.get("exact_colors", True) else "converted",
                      dims=l.get("pixel_size"), short=l.get("short"),
                      map_tiles=l.get("map_tiles"), objects=l.get("objects"),
                      has_bg=l.get("has_bg"), next_level=l.get("next_level")))
            for part in ("fg.png", "bg.png", "tiles.png"):
                p = os.path.join(ldir, part)
                if os.path.isfile(p):
                    add(entry("snes.level.%03d.%s" % (l["index"], part.split(".")[0]),
                              "level-image", p, snes, "png", "converted",
                              dims=png_size(p)))

    # 4. sprites/frames de personagem
    spr = os.path.join(snes, "sprites")
    if os.path.isdir(spr):
        for char in sorted(d for d in os.listdir(spr) if os.path.isdir(os.path.join(spr, d))):
            cdir = os.path.join(spr, char)
            frames = sorted(f for f in os.listdir(cdir) if f.startswith("frame_") and f.endswith(".png"))
            dims = png_size(os.path.join(cdir, frames[0])) if frames else None
            add(entry("snes.sprite.%s" % char, "sprite", fmt="png-indexed",
                      status="validated", dims=dims, frames=len(frames)))
            sheet = os.path.join(cdir, "sheet.png")
            if os.path.isfile(sheet):
                add(entry("snes.sprite.%s.sheet" % char, "sprite-sheet", sheet, snes,
                          "png-indexed", "validated", dims=png_size(sheet)))

    # 5. paletas
    pal_dir = os.path.join(snes, "palettes")
    if os.path.isdir(pal_dir):
        for fn in sorted(f for f in os.listdir(pal_dir) if f.endswith(".json")):
            path = os.path.join(pal_dir, fn)
            data = load_json(path)
            add(entry("snes.palette." + fn[:-5], "palette", path, snes, "json",
                      "converted", colors=len(data.get("colors_rgb", []))))

    # 6. textos (so metadados/hash: o conteudo dos textos e do jogo)
    txt_json = os.path.join(snes, "text", "texts.json")
    if os.path.isfile(txt_json):
        data = load_json(txt_json)
        for t in data.get("entries", []):
            text = t.get("text", "")
            add(entry("snes.text.%03d" % t["index"], "text", fmt="txt",
                      status="extracted", box=[t.get("box_width"), t.get("box_height")],
                      chars=len(text), sha1=False,
                      sha1_12=hashlib.sha1(text.encode("utf-8")).hexdigest()[:12]))

    # 7. assets prontos do motor
    if os.path.isdir(engine):
        lv_dir = os.path.join(engine, "levels")
        if os.path.isdir(lv_dir):
            for fn in sorted(os.listdir(lv_dir)):
                if not fn.endswith(".lvm2"):
                    continue
                path = os.path.join(lv_dir, fn)
                info = parse_lvm2(path) or {}
                idx = int(fn.split("_", 1)[0])
                add(entry("engine.level.%03d" % idx, "engine/level", path, engine,
                          "LVM2", "engine-ready", dims=info.get("dims"),
                          map_tiles=info.get("map_tiles"), tiles=info.get("tiles"),
                          bpp=info.get("bpp"), colors=info.get("colors")))
        sp_dir = os.path.join(engine, "sprites")
        if os.path.isdir(sp_dir):
            for fn in sorted(os.listdir(sp_dir)):
                if not fn.endswith(".lsp2"):
                    continue
                path = os.path.join(sp_dir, fn)
                info = parse_lsp2(path) or {}
                add(entry("engine.sprite." + fn[:-5], "engine/sprite", path, engine,
                          "LSP2", "engine-ready", dims=info.get("dims"),
                          frame_dims=info.get("frame_dims"), frames=info.get("frames")))
        font = os.path.join(engine, "font.lft2")
        if os.path.isfile(font):
            info = parse_lft2(font) or {}
            add(entry("engine.font", "engine/font", font, engine, "LFT2",
                      "engine-ready", dims=info.get("dims"), frames=info.get("frames")))
        texts = os.path.join(engine, "texts.txt2")
        if os.path.isfile(texts):
            info = parse_txt2(texts) or {}
            add(entry("engine.texts", "engine/text", texts, engine, "TXT2",
                      "engine-ready", frames=info.get("frames")))
        hud_txt = os.path.join(engine, "hud", "hud.txt")
        if os.path.isfile(hud_txt):
            with open(hud_txt, "r", encoding="utf-8") as f:
                for line in f:
                    line = line.strip()
                    if not line or line.startswith("#"):
                        continue
                    name, w, h, fn = line.split()[:4]
                    path = safe_asset_path(os.path.join(engine, "hud"), fn)
                    if os.path.isfile(path):
                        add(entry("engine.hud." + name, "engine/hud", path, engine,
                                  "RGBA8888", "engine-ready", dims=(int(w), int(h))))
        ent_txt = os.path.join(engine, "entities", "entities.txt")
        if os.path.isfile(ent_txt):
            with open(ent_txt, "r", encoding="utf-8") as f:
                kinds = [line.split("\t")[0] for line in f
                         if line.strip() and not line.startswith("#")]
            add(entry("engine.entities", "engine/entities", ent_txt, engine, "manifest",
                      "engine-ready", frames=len(kinds), sha1=True))
        ui_txt = os.path.join(engine, "ui", "ui.txt")
        if os.path.isfile(ui_txt):
            with open(ui_txt, "r", encoding="utf-8") as f:
                for line in f:
                    line = line.strip()
                    if not line or line.startswith("#"):
                        continue
                    parts = line.split("\t")
                    if len(parts) >= 4:
                        path = safe_asset_path(os.path.join(engine, "ui"), parts[1])
                        if os.path.isfile(path):
                            add(entry("engine.ui." + parts[0], "engine/ui", path, engine,
                                      "RGBA8888", "engine-ready",
                                      dims=(int(parts[2]), int(parts[3]))))

    return {"version": CATALOG_VERSION, "origin": "snes", "entries": entries,
            "summary": summary}


# --------------------------------------------------------------------------- report
def write_markdown(catalog, path, title):
    lines = ["# " + title, "",
             "Gerado por `tools/visual_catalog.py` a partir das extracoes locais.",
             "Nenhum asset do jogo e copiado: so metadados e hashes.", "",
             "## Resumo por categoria", "",
             "| Categoria | Itens |", "| --- | ---: |"]
    for cat, count in sorted(catalog["summary"].items()):
        lines.append("| `%s` | %d |" % (cat, count))
    lines += ["", "Total: **%d** entradas." % len(catalog["entries"]), "",
              "## Entradas", "",
              "| ID | Status | Formato | Dimensoes | Frames | Arquivo | sha1(12) |",
              "| --- | --- | --- | --- | ---: | --- | --- |"]
    for e in catalog["entries"]:
        dims = "x".join(str(v) for v in e["dims"]) if e.get("dims") else ""
        lines.append("| `%s` | %s | %s | %s | %s | %s | %s |" % (
            e["id"], e.get("status", ""), e.get("format", ""), dims,
            e.get("frames", ""), e.get("file", ""), e.get("sha1_12", "")))
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("origin", choices=["snes"], help="origem do catalogo")
    ap.add_argument("--snes", default="build/snes_assets")
    ap.add_argument("--engine", default="build/engine_assets")
    ap.add_argument("--json", default="build/catalog.json")
    ap.add_argument("--md", default="build/catalog.md")
    args = ap.parse_args()
    if args.origin == "snes":
        if not os.path.isdir(args.snes):
            sys.exit("diretorio SNES nao encontrado: %s" % args.snes)
        cat = snes_catalog(args.snes, args.engine)
        title = "Catalogo visual SNES"
    os.makedirs(os.path.dirname(os.path.abspath(args.json)), exist_ok=True)
    with open(args.json, "w", encoding="utf-8") as f:
        json.dump(cat, f, indent=1, ensure_ascii=False)
    write_markdown(cat, args.md, title)
    print("catalogo %s: %d entradas -> %s / %s" % (
        args.origin, len(cat["entries"]), args.json, args.md))


if __name__ == "__main__":
    main()
