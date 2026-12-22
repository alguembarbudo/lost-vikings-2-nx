#!/usr/bin/env python3
"""Audit the packed param2 hypothesis using local snes_convert.py output.

Reads build/snes_assets/levels/*/meta.json and text/texts.json. No ROM is
modified, uploaded, or required after the conversion output exists.
"""
import argparse
import csv
import json
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

SAMPLES = {
    6: "PRESS 'A' TO TALK TO PEOPLE OR READ HINTS",
    24: "BALEOG'S BIONIC ARM LETS HIM GRAB OBJECTS",
    10: "WHAT COULD YOU POSSIBLY HOPE TO ACCOMPLISH",
    36: "PRESS 'Y' AND WATCH AS SCORCH UNLEASHES HOT FURY",
    78: "ERIK? WHERE'S ERIK? HEY, BALEOG",
}


def norm(value):
    return re.sub(r"\s+", " ", value).strip().upper()


def main():
    root = Path(__file__).resolve().parents[1]
    ap = argparse.ArgumentParser(
        description="Cruza o byte baixo de param2 com os textos extraídos do SNES."
    )
    ap.add_argument("--assets", type=Path, default=root / "build" / "snes_assets")
    ap.add_argument("--out", type=Path, default=root / "build" / "object-param2-audit")
    args = ap.parse_args()

    assets = args.assets.resolve()
    texts_path = assets / "text" / "texts.json"
    levels_dir = assets / "levels"
    if not texts_path.is_file() or not levels_dir.is_dir():
        ap.error("execute snes_convert.py (steps levels text) antes da auditoria")

    text_data = json.loads(texts_path.read_text(encoding="utf-8"))
    entries = text_data.get("entries")
    if not isinstance(entries, list):
        ap.error("formato inválido em text/texts.json: esperado 'entries'")
    texts = {int(x["index"]): str(x.get("text", "")) for x in entries if "index" in x}

    meta_files = sorted(levels_dir.glob("*/meta.json"))
    if not meta_files:
        ap.error("nenhum levels/*/meta.json encontrado")

    rows = []
    by_group = defaultdict(list)
    by_message = defaultdict(list)
    status_counts = Counter()
    high_counts = Counter()
    raw_counts = Counter()
    candidates = 0

    for meta_path in meta_files:
        meta = json.loads(meta_path.read_text(encoding="utf-8"))
        level = str(meta.get("short") or meta.get("name") or meta_path.parent.name)
        for object_index, obj in enumerate(meta.get("objects", [])):
            if not isinstance(obj, list) or len(obj) != 7:
                raise ValueError(f"objeto inválido: {meta_path} #{object_index}: {obj!r}")
            x, y, cx, cy, kind, param1, param2 = map(int, obj)
            raw = param2 & 0xFFFF
            high, low = (raw >> 8) & 0xFF, raw & 0xFF
            text = texts.get(low, "")
            if low == 0:
                status = "LOW_BYTE_ZERO_REVIEW"
            elif low not in texts:
                status = "TEXT_INDEX_MISSING"
            elif not text.strip():
                status = "TEXT_ENTRY_EMPTY"
            else:
                status = "TEXT_FOUND"

            candidate = param1 == 36
            row = {
                "level": level, "level_index": meta.get("index", -1),
                "object_index": object_index, "x": x, "y": y,
                "center_x": cx, "center_y": cy, "kind": kind, "param1": param1,
                "param2_hex": f"0x{raw:04X}", "high_byte_hex": f"0x{high:02X}",
                "low_byte_message_id": low, "candidate_param1_36": candidate,
                "status": status, "text": text.replace("\r", " ").replace("\n", " "),
            }
            rows.append(row)
            raw_counts[(raw, candidate)] += 1
            if candidate:
                candidates += 1
                status_counts[status] += 1
                high_counts[high] += 1
                by_group[(param1, kind)].append(row)
                if low:
                    by_message[low].append(row)

    args.out.mkdir(parents=True, exist_ok=True)
    csv_path = args.out / "objects.csv"
    with csv_path.open("w", newline="", encoding="utf-8-sig") as f:
        writer = csv.DictWriter(f, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)

    checks = {
        str(i): {
            "ok": norm(fragment) in norm(texts.get(i, "")),
            "expected": fragment, "actual": texts.get(i, "")
        }
        for i, fragment in SAMPLES.items()
    }
    summary = {
        "levels": len(meta_files), "objects_total": len(rows),
        "param1_36_candidates": candidates,
        "candidate_status_counts": dict(sorted(status_counts.items())),
        "candidate_high_byte_counts": {
            f"0x{k:02X}": v for k, v in sorted(high_counts.items())
        },
        "candidate_power_of_two_high_with_low_zero": {
            f"0x{k:02X}": sum(
                n for (raw, candidate), n in raw_counts.items()
                if candidate and (raw & 0xFF) == 0 and ((raw >> 8) & 0xFF) == k
                and k and not (k & (k - 1))
            )
            for k in sorted(high_counts)
            if k and not (k & (k - 1))
        },
        "sample_text_checks": checks,
    }
    (args.out / "summary.json").write_text(
        json.dumps(summary, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
    )

    report = [
        "AUDITORIA param2 SNES",
        f"Níveis: {len(meta_files)} | Objetos: {len(rows)} | Candidatos param1=36: {candidates}",
        "", "Status dos candidatos param1=36:",
    ]
    report += [f"  {k}: {v}" for k, v in sorted(status_counts.items())]
    report += ["", "Checagem das mensagens conhecidas:"]
    for mid, check in checks.items():
        report.append(f"  TXT2[{mid}]: {'OK' if check['ok'] else 'FALHOU'} | {check['actual']}")
    report += ["", "Grupos param1/kind:"]
    for (param1, kind), group in sorted(by_group.items()):
        ids = sorted({r["low_byte_message_id"] for r in group})
        highs = sorted({r["high_byte_hex"] for r in group})
        report.append(f"  param1={param1} kind={kind}: n={len(group)} ids={ids} high={highs}")
    report += ["", "IDs de mensagem por byte baixo (param1=36):"]
    for mid, group in sorted(by_message.items()):
        kinds = sorted({r["kind"] for r in group})
        highs = sorted({r["high_byte_hex"] for r in group})
        report.append(
            f"  {mid:3d}: n={len(group):3d} kinds={kinds} high={highs} | "
            f"{texts.get(mid, '').replace(chr(13), ' ').replace(chr(10), ' ')}"
        )
    report_path = args.out / "report.txt"
    report_path.write_text("\n".join(report) + "\n", encoding="utf-8")

    print("=== AUDITORIA param2 SNES ===")
    print(f"Níveis: {len(meta_files)} | Objetos: {len(rows)} | Candidatos param1=36: {candidates}")
    for key, value in sorted(status_counts.items()):
        print(f"{key}: {value}")
    for mid, check in checks.items():
        print(f"TXT2[{mid}]: {'OK' if check['ok'] else 'FAIL'}")
    print(f"CSV: {csv_path}")
    print(f"Resumo: {args.out / 'summary.json'}")
    print(f"Relatório: {report_path}")
    return 0 if all(x["ok"] for x in checks.values()) else 2


if __name__ == "__main__":
    raise SystemExit(main())
