#!/usr/bin/env python3
"""Inventario visual da instalacao DOS do Lost Vikings 2.

Classifica os arquivos da instalacao e da extracao de midia por categoria,
procura formatos de geometria 3D conhecidos e le cabecalhos VBV1 (FMV) e o
diretorio dos .LVL. Nenhum arquivo do jogo e copiado: so metadados e hashes.

Uso:
  python tools/dos_visual_catalog.py \
      --dos "<instalacao DOS>" --extract build/dos_audio \
      --json build/catalog_dos.json --md build/catalog_dos.md
"""
import argparse
import hashlib
import importlib.util
import json
import os
import struct
import sys

CATALOG_VERSION = 1
TOOLS = os.path.dirname(os.path.abspath(__file__))

# extensoes de geometria 3D conhecidas (nenhuma deve aparecer)
MESH_EXT = {".3ds", ".max", ".lwo", ".lws", ".obj", ".ply", ".md2", ".md3", ".mdl",
            ".smd", ".blend", ".fbx", ".gltf", ".glb", ".b3d", ".ase", ".msh",
            ".mesh", ".x", ".pmx", ".mqo", ".c4d", ".ma", ".mb"}
# magics de containers 3D comuns
MESH_MAGIC = [(b"3DS", "3D Studio"), (b"LWO2", "LightWave"), (b"IDP2", "Quake MD2"),
              (b"IDP3", "Quake MD3"), (b"glTF", "glTF"), (b"Kaydara FBX", "FBX")]
# executaveis/binarios de sistema onde magic de 3D seria coincidencia
SKIP_MAGIC_EXT = {".exe", ".dll", ".vxd", ".drv", ".386", ".com", ".cpl", ".x86",
                  ".nec", ".118", ".vb", ".sfa", ".wav", ".son", ".slv", ".ico"}
VIDEO_EXT = {".vb", ".sfa"}
AUDIO_EXT = {".wav", ".son", ".slv"}
LEVEL_EXT = {".lvl"}
DATA_EXT = {".dat", ".cfg", ".lst", ".ini", ".inf", ".txt", ".bat", ".new",
            ".acv", ".csp", ".mpd", ".sbk", ".uc"}
EXE_EXT = {".exe", ".dll", ".vxd", ".drv", ".386", ".com", ".cpl", ".x86",
           ".nec", ".118"}
IMAGE_EXT = {".ico", ".png", ".bmp", ".pcx", ".gif", ".lbm"}


def sha1_short(path):
    h = hashlib.sha1()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()[:12]


def category(ext):
    ext = ext.lower()
    if ext in VIDEO_EXT:
        return "video-fmv"
    if ext in AUDIO_EXT:
        return "audio"
    if ext in LEVEL_EXT:
        return "level"
    if ext in IMAGE_EXT:
        return "image"
    if ext in DATA_EXT:
        return "data"
    if ext in EXE_EXT:
        return "executable"
    return "other"


def parse_vb(path):
    """Cabecalho SIFF/VBV1: VBHD traz dimensoes, quadros e taxa de audio."""
    with open(path, "rb") as f:
        head = f.read(96)
    i = head.find(b"VBHD")
    if head[:4] != b"SIFF" or i < 0 or i + 8 + 16 > len(head):
        return {}
    ver, w, h, x, y, frames, abits, aflags, rate = struct.unpack("<6HBBH", head[i + 8:i + 24])
    return {"dims": [w, h], "frames": frames, "audio_rate": rate,
            "format": "SIFF/VBV1"}


def load_dos_audio():
    path = os.path.join(TOOLS, "dos_audio.py")
    spec = importlib.util.spec_from_file_location("dos_audio", path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def dos_catalog(dos, extract):
    entries = []
    summary = {}
    exts = {}
    mesh_hits = {}
    scanned = 0
    file_errors = []

    def add(e):
        entries.append(e)
        summary[e["category"]] = summary.get(e["category"], 0) + 1

    files = []
    for root, _dirs, names in os.walk(dos):
        for n in names:
            files.append(os.path.join(root, n))

    for path in sorted(files):
        rel = os.path.relpath(path, dos).replace("\\", "/")
        ext = os.path.splitext(path)[1].lower()
        try:
            size = os.path.getsize(path)
        except OSError as exc:
            size = 0
            file_errors.append("%s: stat: %s" % (rel, exc))
        e = exts.setdefault(ext or "(sem ext)", {"count": 0, "bytes": 0})
        e["count"] += 1
        e["bytes"] += size
        if ext in MESH_EXT:
            mesh_hits.setdefault(rel, []).append("extensao de malha 3D")
        if ext not in SKIP_MAGIC_EXT and size < 64 * 1024 * 1024:
            try:
                with open(path, "rb") as f:
                    head = f.read(64)
                scanned += 1
                for magic, label in MESH_MAGIC:
                    if head.startswith(magic):
                        mesh_hits.setdefault(rel, []).append(
                            "magic %s (%s)" % (magic.decode("ascii"), label)
                        )
            except OSError as exc:
                file_errors.append("%s: magic scan: %s" % (rel, exc))
        cat = category(ext)
        if cat in ("video-fmv", "level", "image") or rel.endswith(("DATA.DAT", "STUBBY.DAT")):
            info = {"id": "dos.%s.%s" % (cat, rel.replace("/", ".").replace(" ", "_")),
                    "origin": "dos", "category": cat, "status": "available",
                    "file": rel, "bytes": size, "sha1_12": None,
                    "extension": ext}
            try:
                info["sha1_12"] = sha1_short(path)
            except OSError as exc:
                info["read_error"] = "sha1: %s" % exc
                file_errors.append("%s: sha1: %s" % (rel, exc))
            if ext == ".vb":
                try:
                    info.update(parse_vb(path))
                except OSError as exc:
                    info["read_error"] = (info.get("read_error", "") + "; VB header: %s" % exc).strip("; ")
                    file_errors.append("%s: VB header: %s" % (rel, exc))
            add(info)

    # .LVL: diretorio nomeado (MAPD/MOBD/CPLC/BOXD/RECD)
    lvl_chunks = {}
    lvl_count = 0
    lvl_dos_win = {}
    lvl_errors = []
    lvl_files = {}
    for sub in ("DOS", "WIN95"):
        folder = os.path.join(dos, sub)
        if not os.path.isdir(folder):
            continue
        try:
            names = sorted(n for n in os.listdir(folder) if n.lower().endswith(".lvl"))
        except OSError as exc:
            lvl_errors.append("%s/: %s" % (sub, exc))
            continue
        lvl_files[sub] = names
        lvl_count += len(names)

    try:
        da = load_dos_audio()
    except Exception as exc:  # preserva o restante do catalogo se o parser nao carregar
        da = None
        lvl_errors.append("parser .LVL: %s" % exc)

    if da:
        for sub, names in lvl_files.items():
            folder = os.path.join(dos, sub)
            for name in names:
                try:
                    with open(os.path.join(folder, name), "rb") as f:
                        info = da.parse_lvl(f.read())
                except Exception as exc:  # um arquivo ruim nao deve esconder os niveis seguintes
                    lvl_errors.append("%s/%s: %s" % (sub, name, exc))
                    continue
                for cid in info["chunks"]:
                    lvl_chunks[cid] = lvl_chunks.get(cid, 0) + 1

    dos_dir = os.path.join(dos, "DOS")
    win_dir = os.path.join(dos, "WIN95")
    if "DOS" in lvl_files and "WIN95" in lvl_files:
        try:
            names = lvl_files["DOS"]
            same_names = names == lvl_files["WIN95"]
            identical = sum(1 for n in names
                            if os.path.isfile(os.path.join(win_dir, n)) and
                            sha1_short(os.path.join(dos_dir, n)) == sha1_short(os.path.join(win_dir, n)))
            lvl_dos_win = {"same_names": same_names, "compared": len(names),
                           "identical": identical}
        except OSError as exc:
            lvl_errors.append("comparacao DOS/WIN95: %s" % exc)
    lvl_error = "; ".join(lvl_errors) if lvl_errors else None

    # extracao de midia (WAV por pasta + sheets PNG do FMV)
    if extract and os.path.isdir(extract):
        for sub in sorted(os.listdir(extract)):
            p = os.path.join(extract, sub)
            if os.path.isdir(p):
                wavs = [os.path.join(r, n) for r, _d, ns in os.walk(p) for n in ns
                        if n.lower().endswith(".wav")]
                pngs = [os.path.join(r, n) for r, _d, ns in os.walk(p) for n in ns
                        if n.lower().endswith(".png")]
                if wavs:
                    add({"id": "dos.extract.%s.wav" % sub, "origin": "dos",
                         "category": "extracted-" + ("video" if sub == "fmv" else "audio"),
                         "status": "extracted", "folder": sub, "files": len(wavs),
                         "bytes": sum(os.path.getsize(w) for w in wavs)})
                for png in sorted(pngs):
                    add({"id": "dos.extract.%s.%s" % (sub, os.path.basename(png)),
                         "origin": "dos", "category": "extracted-video-sheet",
                         "status": "extracted",
                         "file": os.path.relpath(png, extract).replace("\\", "/"),
                         "bytes": os.path.getsize(png), "sha1_12": sha1_short(png)})

    return {
        "version": CATALOG_VERSION,
        "origin": "dos",
        "entries": entries,
        "summary": summary,
        "file_errors": file_errors,
        "extensions": dict(sorted(exts.items(), key=lambda kv: -kv[1]["count"])),
        "mesh_scan": {"mesh_extensions_found": [
                          {"file": name, "why": "; ".join(reasons)}
                          for name, reasons in sorted(mesh_hits.items())
                      ], "files_scanned": scanned,
                      "verdict": "nenhuma geometria 3D identificada" if not mesh_hits
                      else "possivel geometria 3D: revisar"},
        "levels": {"count": lvl_count, "chunk_presence": lvl_chunks,
                   "dos_vs_win95": lvl_dos_win, "error": lvl_error},
    }


def write_json(cat, path):
    """Write the catalog JSON and close the file deterministically."""
    with open(path, "w", encoding="utf-8") as f:
        json.dump(cat, f, indent=1, ensure_ascii=False)


def write_markdown(cat, path):
    lines = ["# Catalogo visual DOS", "",
             "Gerado por `tools/dos_visual_catalog.py`. Nenhum arquivo do jogo e copiado.",
             "", "## Verificacao de 3D", ""]
    ms = cat["mesh_scan"]
    lines.append("- Arquivos com extensao/magic de malha 3D: **%d**." % len(ms["mesh_extensions_found"]))
    lines.append("- Arquivos de dados inspecionados: %d." % ms["files_scanned"])
    lines.append("- Veredito: **%s**." % ms["verdict"])
    lines += ["", "## Niveis", "",
              "- Arquivos `.LVL`: %d." % cat["levels"]["count"],
              "- Presenca de blocos: " + ", ".join(
                  "%s=%d" % (k, v) for k, v in sorted(cat["levels"]["chunk_presence"].items())),
              "- DOS vs WIN95: %s." % json.dumps(cat["levels"]["dos_vs_win95"]),
              "- Erro ao ler .LVL: %s." % (cat["levels"].get("error") or "nenhum"),
              "- Erros isolados de arquivo: %d." % len(cat.get("file_errors", [])),
              "", "## Entradas visuais", "",
              "| ID | Categoria | Formato | Dimensoes | Frames | Arquivo | sha1(12) |",
              "| --- | --- | --- | --- | ---: | --- | --- |"]
    for e in cat["entries"]:
        dims = "x".join(str(v) for v in e["dims"]) if e.get("dims") else ""
        lines.append("| `%s` | %s | %s | %s | %s | %s | %s |" % (
            e["id"], e["category"], e.get("format", e.get("extension", "")), dims,
            e.get("frames", ""), e.get("file", e.get("folder", "")), e.get("sha1_12", "")))
    lines += ["", "## Arquivos por extensao", "",
              "| Ext | Arquivos | MB |", "| --- | ---: | ---: |"]
    for ext, v in cat["extensions"].items():
        lines.append("| `%s` | %d | %.1f |" % (ext, v["count"], v["bytes"] / 1048576))
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--dos", default=os.environ.get("LV2_DOS", ""))
    ap.add_argument("--extract", default="build/dos_audio")
    ap.add_argument("--json", default="build/catalog_dos.json")
    ap.add_argument("--md", default="build/catalog_dos.md")
    args = ap.parse_args()
    if not args.dos or not os.path.isdir(args.dos):
        sys.exit("instalacao DOS nao encontrada: %s" % args.dos)
    cat = dos_catalog(args.dos, args.extract)
    os.makedirs(os.path.dirname(os.path.abspath(args.json)), exist_ok=True)
    write_json(cat, args.json)
    write_markdown(cat, args.md)
    print("catalogo DOS: %d entradas, 3D=%s -> %s / %s" % (
        len(cat["entries"]), cat["mesh_scan"]["verdict"], args.json, args.md))


if __name__ == "__main__":
    main()
