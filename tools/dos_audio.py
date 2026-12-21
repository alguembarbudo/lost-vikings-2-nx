#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""dos_audio.py - valida e extrai a mídia de áudio/FMV da versão DOS de LV2.

O jogo DOS (The Lost Vikings 2) guarda a mídia em formatos próprios:

  MUSIC/*.SON   container SIFF ("SOUN"): PCM 8-bit mono 22050 Hz.
                Os .WAV pareados são a mesma trilha (14 de 15 idênticos).
  SPEECH/*.WAV  725 falas em WAV PCM 8-bit mono 22050 Hz.
  SOUND/*.SLV   banco de sons "DATA": amostras .smp nomeadas + diretório
                "RRLC" no fim do arquivo.
  FMV/*.VB      container SIFF ("VBV1"): vídeo 320x240 + trilha de áudio
                8-bit mono 22050 Hz embutida em blocos.
  SFADEMO/TRAILER.SFA  filme Interplay MVE (vídeo + áudio comprimido).
  SFADEMO/DATA.DAT    arquivo de dados com diretório embutido.

Uso típico (a partir da raiz do repositório):

    python tools/dos_audio.py --dos "C:\\jogos\\LV2iso" --out build/dos_audio

O script usa apenas a biblioteca padrão do Python. Ele só LÊ a instalação
original do jogo; tudo o que é gravado vai para --out.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shutil
import struct
import sys
import wave
from collections import Counter
from pathlib import Path

# ---------------------------------------------------------------------------
# utilidades
# ---------------------------------------------------------------------------


def u16le(data, offset):
    return struct.unpack_from("<H", data, offset)[0]


def u32le(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def u32be(data, offset):
    return struct.unpack_from(">I", data, offset)[0]


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def clock(seconds):
    seconds = int(round(seconds))
    return "%d:%02d:%02d" % (seconds // 3600, (seconds // 60) % 60, seconds % 60)


def write_wav(path, pcm, rate, channels=1, sampwidth=1):
    path.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(path), "wb") as w:
        w.setnchannels(channels)
        w.setsampwidth(sampwidth)
        w.setframerate(rate)
        w.writeframes(pcm)
    return path


def siff_chunks(data, start=12):
    """Chunks SIFF: fourcc (4 B) + tamanho big-endian (4 B) + payload."""
    chunks = []
    pos = start
    while pos + 8 <= len(data):
        cid = data[pos:pos + 4].decode("latin1")
        size = u32be(data, pos + 4)
        if pos + 8 + size > len(data):
            raise ValueError("chunk SIFF %r estoura o arquivo" % cid)
        chunks.append((cid, pos, data[pos + 8:pos + 8 + size]))
        pos += 8 + size
    return chunks, pos


def riff_chunks(data):
    """Chunks RIFF/WAVE: fourcc + tamanho little-endian + payload (padded)."""
    if data[:4] != b"RIFF" or data[8:12] != b"WAVE":
        raise ValueError("não é um WAV RIFF/WAVE")
    chunks = []
    pos = 12
    while pos + 8 <= len(data):
        cid = data[pos:pos + 4].decode("latin1")
        size = u32le(data, pos + 4)
        if pos + 8 + size > len(data):
            raise ValueError("chunk RIFF %r estoura o arquivo" % cid)
        chunks.append((cid, pos, data[pos + 8:pos + 8 + size]))
        pos += 8 + size + (size & 1)
    return chunks, pos


def chunk_payloads(chunks):
    return {cid: payload for cid, _pos, payload in chunks}


# ---------------------------------------------------------------------------
# MUSIC: SIFF/SOUN
# ---------------------------------------------------------------------------


def parse_son(data):
    """Decodifica um .SON (SIFF/SOUN com SHDR + BODY)."""
    if data[:4] != b"SIFF" or data[8:12] != b"SOUN":
        raise ValueError("não é um SIFF/SOUN")
    chunks, end = siff_chunks(data, 12)
    parts = chunk_payloads(chunks)
    if "SHDR" not in parts or "BODY" not in parts:
        raise ValueError("SON sem SHDR/BODY")
    duration, rate, bits, flags = struct.unpack_from("<IHBB", parts["SHDR"], 0)
    return {
        "chunks": [cid for cid, _pos, _pl in chunks],
        "siff_size_ok": u32be(data, 4) + 8 == len(data),
        "leftover": len(data) - end,
        "duration": duration,
        "rate": rate,
        "bits": bits,
        "flags": flags,
        "stereo": bool(flags & 1),
        "pcm": parts["BODY"],
    }


def extract_music(dos, out):
    src = dos / "MUSIC"
    entries = []
    if not src.is_dir():
        return entries
    for son_path in sorted(src.glob("*.SON")):
        data = son_path.read_bytes()
        son = parse_son(data)
        name = son_path.stem.lower()
        entry = {
            "file": son_path.name,
            "son_bytes": len(data),
            "rate": son["rate"],
            "bits": son["bits"],
            "channels": 2 if son["stereo"] else 1,
            "duration_seconds": round(len(son["pcm"]) / son["rate"], 2),
            "pcm_bytes": len(son["pcm"]),
            "pcm_sha256": sha256(son["pcm"]),
            "shdr_duration": son["duration"],
            "siff_size_ok": son["siff_size_ok"],
        }
        out_wav = out / "music" / (name + ".wav")
        write_wav(out_wav, son["pcm"], son["rate"], entry["channels"])
        entry["extracted"] = out_wav.relative_to(out).as_posix()

        wav_path = son_path.with_suffix(".WAV")
        if wav_path.is_file():
            wdata = wav_path.read_bytes()
            chunks, end = riff_chunks(wdata)
            parts = chunk_payloads(chunks)
            fmt = parts.get("fmt ")
            audio_format, ch, rate, _byterate, _align, bits = struct.unpack_from("<HHIIHH", fmt, 0)
            wpcm = parts.get("data", b"")
            ndiff = sum(1 for a, b in zip(son["pcm"], wpcm) if a != b)
            entry.update({
                "wav_file": wav_path.name,
                "wav_bytes": len(wdata),
                "wav_chunks": [cid for cid, _pos, _pl in chunks],
                "wav_rate": rate,
                "wav_bits": bits,
                "wav_channels": ch,
                "wav_pcm_equal": son["pcm"] == wpcm,
                "wav_pcm_diff_bytes": ndiff,
                "wav_extra_bytes": len(wdata) - len(data),
            })
        entries.append(entry)
    return entries


# ---------------------------------------------------------------------------
# SPEECH: WAV PCM
# ---------------------------------------------------------------------------


def scan_speech(dos, out, copy):
    src = dos / "SPEECH"
    result = {
        "count": 0,
        "copied": 0,
        "total_seconds": 0.0,
        "pcm_bytes": 0,
        "formats": {},
        "chunk_layouts": {},
        "files": [],
    }
    if not src.is_dir():
        return result
    formats = Counter()
    layouts = Counter()
    for wav_path in sorted(src.glob("*.WAV")):
        data = wav_path.read_bytes()
        chunks, _end = riff_chunks(data)
        parts = chunk_payloads(chunks)
        fmt = parts.get("fmt ")
        audio_format, ch, rate, _byterate, _align, bits = struct.unpack_from("<HHIIHH", fmt, 0)
        pcm = parts.get("data", b"")
        with wave.open(str(wav_path), "rb") as w:
            frames = w.getnframes()
            params = (w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getcomptype())
        if params[0] != ch or params[2] != rate:
            raise ValueError("%s: header RIFF e módulo wave divergem" % wav_path.name)
        seconds = frames / rate
        formats["%d ch, %d bits, %d Hz, %s" % (ch, bits, rate, params[3])] += 1
        layouts["+".join(cid for cid, _p, _pl in chunks)] += 1
        result["count"] += 1
        result["total_seconds"] += seconds
        result["pcm_bytes"] += len(pcm)
        result["files"].append({
            "file": wav_path.name,
            "bytes": len(data),
            "seconds": round(seconds, 3),
            "sha256": sha256(pcm),
        })
        if copy:
            dst = out / "speech" / wav_path.name
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(wav_path, dst)
            result["copied"] += 1
    result["total_seconds"] = round(result["total_seconds"], 2)
    result["formats"] = dict(formats)
    result["chunk_layouts"] = dict(layouts)
    return result


# ---------------------------------------------------------------------------
# SOUND: bancos .SLV
# ---------------------------------------------------------------------------


def parse_slv_sample_header(data, pos):
    """Cabeçalho de amostra do banco SLV (62 bytes) ou None se inválido."""
    if pos < 0 or pos + 70 > len(data):
        return None
    length, rate, bits, channels, name_end = struct.unpack_from("<5I", data, pos)
    if bits != 8 or channels != 1 or name_end != pos + 62:
        return None
    if not (4000 <= rate <= 96000) or not (1 <= length <= len(data)):
        return None
    if pos + 70 + length > len(data):
        return None
    raw_name = data[pos + 50:pos + 62]
    name = raw_name.split(b"\0", 1)[0]
    if len(name) < 3 or not all(32 <= c < 127 for c in name):
        return None
    return {
        "name": name.decode("latin1"),
        "length": length,
        "rate": rate,
        "header_pos": pos,
    }


def parse_slv(data):
    """Decodifica um banco .SLV.

    Estrutura observada:
      'DATA' + u32 + u32  (preâmbulo de 12 bytes)
      registros: c[62 B: u32 tamanho, u32 taxa, u32 bits, u32 canais,
                     u32 fim_do_nome, 20 B zeros, 10 B zeros, nome[12]]
                 8 B reservados (sempre zero)
                 PCM (tamanho bytes) + 0..3 B de padding
      trailer: 'SOUN' + ponteiro
      'RRLC' + u32 tamanho BE + u32 n + n*u32 entradas
              (entradas = cabeçalho+8; as 4 últimas são metadados)
    """
    if data[:4] != b"DATA":
        raise ValueError("não é um banco DATA")
    rrlc = data.rfind(b"RRLC")
    if rrlc < 0:
        raise ValueError("sem diretório RRLC")
    payload_size = u32be(data, rrlc + 4)
    count = u32le(data, rrlc + 8)
    entries = list(struct.unpack_from("<%dI" % count, data, rrlc + 12))
    if payload_size != 4 + 4 * count:
        raise ValueError("tamanho do RRLC incoerente")
    samples = []
    meta = []
    for entry in entries:
        if entry & 0x40000000 or meta:
            meta.append(entry)
            continue
        header = parse_slv_sample_header(data, entry - 8)
        if header is None:
            raise ValueError("entrada RRLC 0x%08x não aponta para um cabeçalho" % entry)
        header["pcm"] = data[header["header_pos"] + 70:header["header_pos"] + 70 + header["length"]]
        samples.append(header)
    return {
        "samples": samples,
        "metadata": meta,
        "rrlc_pos": rrlc,
        "prelude": data[:12].hex(" "),
        "trailer": data[rrlc - 16:rrlc].hex(" "),
    }


def extract_sound_banks(dos, out):
    src = dos / "SOUND"
    banks = []
    if not src.is_dir():
        return banks
    for slv_path in sorted(src.glob("*.SLV")):
        data = slv_path.read_bytes()
        bank = parse_slv(data)
        name = slv_path.stem.lower()
        entry = {
            "file": slv_path.name,
            "bytes": len(data),
            "samples": len(bank["samples"]),
            "metadata": ["0x%08x" % v for v in bank["metadata"]],
            "pcm_seconds": round(sum(s["length"] / s["rate"] for s in bank["samples"]), 2),
            "names": [s["name"] for s in bank["samples"]],
            "rates": sorted({s["rate"] for s in bank["samples"]}),
        }
        for i, sample in enumerate(bank["samples"]):
            dst = out / "sfx" / name / ("%03d_%s.wav" % (i, Path(sample["name"]).stem))
            write_wav(dst, sample["pcm"], sample["rate"])
        entry["extracted_dir"] = (out / "sfx" / name).relative_to(out).as_posix()
        banks.append(entry)
    return banks


# ---------------------------------------------------------------------------
# FMV: SIFF/VBV1
# ---------------------------------------------------------------------------


def parse_vb(data):
    """Decodifica um .VB (SIFF/VBV1).

    VBHD (32 B): versão u16, largura u16, altura u16, x u16, y u16,
                 quadros u16, bits de áudio u8, flags de áudio u8, taxa u16,
                 16 B reservados.
    BODY: blocos [u32 tamanho (inclui o preâmbulo de 6 B), u16 flags, partes].
    flags: bit0 = campo u32 extra; bit2 = áudio ([u32 tam][PCM]);
           bit3 = vídeo ([u32 tam][dados]); bit4 = paleta ([u32 tam][dados]);
           bit5 = duração u16; bit7 = marcador sem payload.
    Os tamanhos das partes incluem os próprios u32.
    """
    if data[:4] != b"SIFF" or data[8:12] != b"VBV1" or data[12:16] != b"VBHD":
        raise ValueError("não é um SIFF/VBV1/VBHD")
    (version, width, height, xoff, yoff, frames, abits, aflags, rate) = \
        struct.unpack_from("<HHHHHHBBH", data, 0x14)
    body_size = u32be(data, 0x38)
    body = data[0x3C:0x3C + body_size]
    pos = 0
    blocks = 0
    video_blocks = 0
    audio_parts = []
    extra_fields = []
    palette_bytes = 0
    duration_ms = 0
    flags_count = Counter()
    while pos + 6 <= len(body):
        bsize, bflags = struct.unpack_from("<IH", body, pos)
        if bsize < 6 or pos + bsize > len(body):
            raise ValueError("bloco inválido em %d" % pos)
        p = pos + 6
        end = pos + bsize
        if bflags & 1:
            extra_fields.append(u32le(body, p))
            p += 4
        if bflags & 4:
            size = u32le(body, p)
            audio_parts.append(body[p + 4:p + size])
            p += size
        if bflags & 8:
            size = u32le(body, p)
            p += size
            video_blocks += 1
        if bflags & 16:
            size = u32le(body, p)
            palette_bytes += size - 4
            p += size
        if bflags & 32:
            duration_ms += u16le(body, p)
            p += 2
        if p != end:
            raise ValueError("bloco %d com %d bytes não consumidos" % (blocks, end - p))
        flags_count["0x%02x" % bflags] += 1
        blocks += 1
        pos = end
    if pos != len(body):
        raise ValueError("sobraram %d bytes no BODY" % (len(body) - pos))
    audio = b"".join(audio_parts)
    return {
        "version": version,
        "width": width,
        "height": height,
        "offset": [xoff, yoff],
        "frames_header": frames,
        "audio_bits": abits,
        "audio_flags": aflags,
        "rate": rate,
        "bytes": len(data),
        "siff_size_ok": u32be(data, 4) + 8 == len(data),
        "body_bytes": len(body),
        "blocks": blocks,
        "video_blocks": video_blocks,
        "block_flags": dict(flags_count),
        "audio_bytes": len(audio),
        "audio_seconds": round(len(audio) / rate, 2) if rate else 0.0,
        "palette_bytes": palette_bytes,
        "duration_ms": duration_ms,
        "fps": round(1000.0 * blocks / duration_ms, 2) if duration_ms else None,
        "extra_fields": extra_fields,
        "audio": audio,
    }


def extract_fmv(dos, out):
    src = dos / "FMV"
    entries = []
    if not src.is_dir():
        return entries
    for vb_path in sorted(src.glob("*.VB")):
        vb = parse_vb(vb_path.read_bytes())
        entry = {k: v for k, v in vb.items() if k not in ("audio", "extra_fields")}
        entry["file"] = vb_path.name
        entry["extra_fields_sample"] = ["0x%08x" % v for v in vb["extra_fields"][:8]]
        if vb["audio"]:
            dst = out / "fmv" / (vb_path.stem.lower() + ".wav")
            write_wav(dst, vb["audio"], vb["rate"])
            entry["extracted"] = dst.relative_to(out).as_posix()
        entries.append(entry)
    return entries


# ---------------------------------------------------------------------------
# SFADEMO: TRAILER.SFA (Interplay MVE)
# ---------------------------------------------------------------------------

MVE_CHUNK_NAMES = {0: "init_audio", 1: "audio", 2: "init_video", 3: "video", 4: "shutdown", 5: "end"}
MVE_OP_NAMES = {
    0x00: "end_stream", 0x01: "end_chunk", 0x02: "timer", 0x03: "audio_init",
    0x04: "audio_start_stop", 0x05: "video_init", 0x06: "video_buffer",
    0x07: "send_buffer", 0x08: "audio_frame", 0x09: "audio_silence",
    0x0A: "video_mode", 0x0B: "gradient", 0x0C: "palette", 0x0D: "palette_compressed",
    0x0E: "op0e", 0x0F: "decoding_map", 0x10: "video_data_alt", 0x11: "video_data",
    0x12: "op12", 0x13: "op13", 0x14: "op14", 0x15: "op15",
}


def iter_mve_ops(payload):
    pos = 0
    while pos + 4 <= len(payload):
        length, otype, version = struct.unpack_from("<HBB", payload, pos)
        if pos + 4 + length > len(payload):
            raise ValueError("opcode estoura o chunk")
        yield otype, version, payload[pos + 4:pos + 4 + length]
        pos += 4 + length
    if pos != len(payload):
        raise ValueError("bytes sobrando no chunk")


def parse_mve(data):
    if not data.startswith(b"Interplay MVE File\x1a\x00"):
        raise ValueError("não é um MVE da Interplay")
    info = {
        "bytes": len(data),
        "version_bytes": data[20:26].hex(" "),
        "chunks": Counter(),
        "opcodes": Counter(),
        "op_versions": Counter(),
        "timer": None,
        "audio_init": None,
        "video_init": None,
        "video_mode": None,
        "palette_ops": 0,
        "decoding_map_ops": 0,
        "video_data_ops": 0,
        "send_buffer_ops": 0,
        "audio_data_frames": 0,
        "audio_silence_frames": 0,
        "audio_stream_masks": Counter(),
        "audio_data_declared_bytes": 0,
        "audio_silence_declared_bytes": 0,
        "video_frames": 0,
    }
    pos = 26
    while pos + 4 <= len(data):
        length, ctype = struct.unpack_from("<HH", data, pos)
        if pos + 4 + length > len(data):
            raise ValueError("chunk estoura o arquivo")
        payload = data[pos + 4:pos + 4 + length]
        info["chunks"][ctype] += 1
        for otype, version, op in iter_mve_ops(payload):
            info["opcodes"][otype] += 1
            info["op_versions"][(otype, version)] += 1
            if otype == 0x02 and len(op) >= 6:
                info["timer"] = list(struct.unpack_from("<IH", op, 0))
            elif otype == 0x03 and len(op) >= 10:
                unknown, flags, rate, buflen = struct.unpack_from("<HHHI", op, 0)
                info["audio_init"] = {
                    "unknown": unknown, "flags": flags, "rate": rate,
                    "buffer_bytes": buflen,
                    "stereo": bool(flags & 1), "bits16": bool(flags & 2),
                    "compressed": bool(flags & 4),
                }
            elif otype == 0x05 and len(op) >= 6 and info["video_init"] is None:
                info["video_init"] = list(struct.unpack_from("<HHH", op, 0))
            elif otype == 0x0A and len(op) >= 6 and info["video_mode"] is None:
                info["video_mode"] = list(struct.unpack_from("<HHH", op, 0))
            elif otype in (0x0C, 0x0D):
                info["palette_ops"] += 1
            elif otype == 0x0F:
                info["decoding_map_ops"] += 1
            elif otype == 0x11:
                info["video_data_ops"] += 1
                info["video_frames"] += 1
            elif otype == 0x07:
                info["send_buffer_ops"] += 1
            elif otype in (0x08, 0x09) and len(op) >= 6:
                _seq, mask, slen = struct.unpack_from("<HHH", op, 0)
                info["audio_stream_masks"][mask] += 1
                if otype == 0x08:
                    info["audio_data_frames"] += 1
                    info["audio_data_declared_bytes"] += slen
                else:
                    info["audio_silence_frames"] += 1
                    info["audio_silence_declared_bytes"] += slen
        pos += 4 + length
    info["chunks_end_ok"] = pos == len(data)
    if info["timer"]:
        rate, subdiv = info["timer"]
        frame_ms = rate * subdiv / 1000.0
        info["frame_ms"] = round(frame_ms, 3)
        info["fps"] = round(1000.0 / frame_ms, 2)
        info["video_seconds"] = round(info["video_frames"] * frame_ms / 1000.0, 1)
        if info["audio_init"]:
            rate = info["audio_init"]["rate"]
            frames = info["audio_data_declared_bytes"] // 4  # 16-bit estéreo
            info["audio_seconds"] = round(frames / rate, 1)
    info["chunks"] = {MVE_CHUNK_NAMES.get(k, "0x%02x" % k): v for k, v in sorted(info["chunks"].items())}
    info["opcodes"] = {MVE_OP_NAMES.get(k, "0x%02x" % k): v for k, v in sorted(info["opcodes"].items())}
    info["op_versions"] = {
        "%s v%d" % (MVE_OP_NAMES.get(k, "0x%02x" % k), v): c
        for (k, v), c in sorted(info["op_versions"].items())
    }
    info["audio_stream_masks"] = {"0x%04x" % k: v for k, v in sorted(info["audio_stream_masks"].items())}
    return info


# ---------------------------------------------------------------------------
# SFADEMO: DATA.DAT
# ---------------------------------------------------------------------------


def parse_data_dat(data):
    names = [
        {"offset": m.start(), "name": m.group().decode("latin1")}
        for m in re.finditer(rb"[A-Za-z0-9_\-]{2,12}\.[A-Za-z0-9]{2,4}", data)
    ]
    return {
        "bytes": len(data),
        "embedded_names": names[:32],
        "head_hex": data[:64].hex(" "),
        "note": ("container binário próprio do demo DOS; o diretório embutido cita "
                 "COLOR.PAL e FONT0.FON, mas o layout completo não está mapeado"),
    }


# ---------------------------------------------------------------------------
# níveis DOS/WIN95
# ---------------------------------------------------------------------------


def scan_levels(dos):
    result = {}
    for sub in ("DOS", "WIN95"):
        folder = dos / sub
        if folder.is_dir():
            files = sorted(folder.glob("*.LVL"))
            result[sub] = {"count": len(files), "files": [f.name for f in files]}
    if "DOS" in result and "WIN95" in result:
        result["same_names"] = sorted(result["DOS"]["files"]) == sorted(result["WIN95"]["files"])
        identical = 0
        for name in result["DOS"]["files"]:
            a = dos / "DOS" / name
            b = dos / "WIN95" / name
            if a.is_file() and b.is_file() and a.read_bytes() == b.read_bytes():
                identical += 1
        result["identical_files"] = identical
    return result


# ---------------------------------------------------------------------------
# relatório
# ---------------------------------------------------------------------------


def build_report(index):
    lines = []
    add = lines.append
    add("# Mídia DOS - The Lost Vikings 2")
    add("")
    add("Relatório gerado por `tools/dos_audio.py` a partir de `%s`." % index["dos_root"])
    add("")
    add("## Música (`MUSIC/`)")
    add("")
    music = index["music"]
    if music:
        equal = sum(1 for m in music if m.get("wav_pcm_equal"))
        add("- %d trilhas `.SON` (SIFF/SOUN: `SHDR` com duração/taxa/bits + `BODY` com PCM 8-bit mono 22050 Hz)."
            % len(music))
        add("- %d de %d pares `.WAV` têm PCM idêntico ao `.SON`." % (equal, len(music)))
        for m in music:
            if m.get("wav_file") and not m.get("wav_pcm_equal"):
                add("- `%s` difere do WAV pareado em %d bytes (diferenças de ±1..5 LSB; WAV tem %d bytes a mais)."
                    % (m["file"], m["wav_pcm_diff_bytes"], m.get("wav_extra_bytes", 0)))
        total = sum(m["duration_seconds"] for m in music)
        add("- Duração total: %s." % clock(total))
        add("")
        add("| Trilha | Segundos | WAV igual |")
        add("|---|---:|---|")
        for m in music:
            add("| %s | %.2f | %s |" % (m["file"], m["duration_seconds"],
                                      "sim" if m.get("wav_pcm_equal") else "não"))
    else:
        add("- nenhuma trilha encontrada.")
    add("")
    add("## Voz (`SPEECH/`)")
    add("")
    speech = index["speech"]
    add("- %d WAV, %s no total, %d bytes de PCM." % (speech["count"], clock(speech["total_seconds"]),
                                                    speech["pcm_bytes"]))
    for fmt, count in sorted(speech["formats"].items()):
        add("- Formato: %s (%d arquivos)." % (fmt, count))
    for layout, count in sorted(speech["chunk_layouts"].items()):
        add("- Chunks RIFF: `%s` (%d arquivos)." % (layout, count))
    add("- Cópias gravadas em `speech/`: %d." % speech["copied"])
    add("")
    add("## Efeitos sonoros (`SOUND/*.SLV`)")
    add("")
    banks = index["sound_banks"]
    if banks:
        samples = sum(b["samples"] for b in banks)
        seconds = sum(b["pcm_seconds"] for b in banks)
        add("- %d bancos, %d amostras nomeadas, %s de áudio." % (len(banks), samples, clock(seconds)))
        add("- Estrutura: `DATA` + preâmbulo de 12 B; registros com cabeçalho de 62 B "
            "(tamanho, taxa, bits, canais, fim do nome), 8 B reservados, PCM e 0-3 B de padding; "
            "trailer `SOUN` + diretório `RRLC` no fim do arquivo.")
        add("- As entradas do `RRLC` apontam para cabeçalho+8 e as 4 últimas são metadados.")
        add("")
        add("| Banco | Amostras | Segundos |")
        add("|---|---:|---:|")
        for b in banks:
            add("| %s | %d | %.2f |" % (b["file"], b["samples"], b["pcm_seconds"]))
    else:
        add("- nenhum banco encontrado.")
    add("")
    add("## FMV (`FMV/*.VB`)")
    add("")
    fmv = index["fmv"]
    if fmv:
        add("- SIFF/VBV1: `VBHD` de 32 B (320x240, quadros, áudio) + `BODY` com blocos.")
        add("- Bloco: `u32 tamanho` + `u16 flags` + partes; bit0 = campo u32, bit2 = áudio, "
            "bit3 = vídeo, bit4 = paleta, bit5 = duração, bit7 = marcador.")
        add("")
        add("| Filme | Quadros | Duração | fps | Áudio |")
        add("|---|---:|---:|---:|---:|")
        for f in fmv:
            add("| %s | %d | %s | %s | %s |" % (
                f["file"], f["frames_header"],
                clock(f["duration_ms"] / 1000.0),
                "%.2f" % f["fps"] if f["fps"] else "-",
                clock(f["audio_seconds"])))
        add("")
        add("- A trilha de áudio (PCM 8-bit mono) foi extraída para `fmv/*.wav`.")
        add("- O vídeo `VBV1` ainda não é decodificado (fica para o motor).")
    else:
        add("- nenhum FMV encontrado.")
    add("")
    add("## Filme (`SFADEMO/TRAILER.SFA`, Interplay MVE)")
    add("")
    mve = index["mve"]
    if mve:
        add("- Header: `Interplay MVE File\\x1a\\0` + 6 bytes de versão (`%s`)." % mve["version_bytes"])
        add("- Chunks: %s." % ", ".join("%s: %d" % (k, v) for k, v in mve["chunks"].items()))
        add("- Opcodes: %s." % ", ".join("%s: %d" % (k, v) for k, v in mve["opcodes"].items()))
        if mve.get("timer"):
            add("- Timer: %d us x %d = %.1f ms por quadro (%.2f fps)." % (
                mve["timer"][0], mve["timer"][1], mve["frame_ms"], mve["fps"]))
        if mve.get("video_mode"):
            add("- Modo de vídeo: %dx%d, flags 0x%x." % tuple(mve["video_mode"]))
        if mve.get("audio_init"):
            ai = mve["audio_init"]
            add("- Áudio: %d Hz, %s%s%s." % (
                ai["rate"], "estéreo" if ai["stereo"] else "mono",
                ", 16 bits" if ai["bits16"] else ", 8 bits",
                ", comprimido" if ai["compressed"] else ", PCM"))
        add("- Vídeo: %d quadros; duração estimada %s." % (mve["video_frames"], clock(mve.get("video_seconds", 0))))
        add("- Áudio: %d quadros de dados + %d de silêncio; ~%s." % (
            mve["audio_data_frames"], mve["audio_silence_frames"], clock(mve.get("audio_seconds", 0))))
        add("- A decodificação do vídeo/áudio MVE fica para o motor (opcodes documentados em multimedia.cx).")
    else:
        add("- filme MVE não encontrado.")
    add("")
    add("## Dados (`SFADEMO/DATA.DAT`)")
    add("")
    dd = index["data_dat"]
    if dd:
        add("- %d bytes; nomes embutidos: %s." % (
            dd["bytes"], ", ".join(n["name"] for n in dd["embedded_names"]) or "nenhum"))
        add("- %s." % dd["note"])
    else:
        add("- não encontrado.")
    add("")
    add("## Níveis (`DOS/` e `WIN95/`)")
    add("")
    levels = index["levels"]
    for sub in ("DOS", "WIN95"):
        if sub in levels:
            add("- `%s/`: %d arquivos `.LVL`." % (sub, levels[sub]["count"]))
    if "same_names" in levels:
        add("- Mesmos nomes nos dois diretórios: %s; %d arquivos idênticos." % (
            "sim" if levels["same_names"] else "não", levels.get("identical_files", 0)))
    add("")
    return "\n".join(lines) + "\n"


# ---------------------------------------------------------------------------
# main
# ---------------------------------------------------------------------------


def find_dos_root(explicit):
    candidates = [explicit, os.environ.get("LV2_DOS"),
                  str(Path.home() / "Downloads" / "LV2iso")]
    for candidate in candidates:
        if candidate and Path(candidate).is_dir():
            return Path(candidate)
    return None


def main(argv=None):
    parser = argparse.ArgumentParser(
        description="Valida e extrai a mídia de áudio/FMV da versão DOS de LV2.")
    parser.add_argument("--dos", help="diretório da instalação DOS "
                                      "(default: $LV2_DOS ou ~/Downloads/LV2iso)")
    parser.add_argument("--out", default="build/dos_audio",
                        help="diretório de saída (default: build/dos_audio)")
    parser.add_argument("--no-copy", action="store_true",
                        help="não copia os WAV de fala para a saída")
    args = parser.parse_args(argv)

    dos = find_dos_root(args.dos)
    if dos is None:
        parser.error("instalação DOS não encontrada; use --dos")
    out = Path(args.out)

    print("== DOS: %s ==" % dos)
    out.mkdir(parents=True, exist_ok=True)

    index = {
        "tool": "dos_audio.py",
        "dos_root": str(dos),
        "output": str(out),
    }

    print("== música (MUSIC) ==")
    index["music"] = extract_music(dos, out)
    equal = sum(1 for m in index["music"] if m.get("wav_pcm_equal"))
    print("  %d trilhas (%d idênticas ao WAV)" % (len(index["music"]), equal))

    print("== voz (SPEECH) ==")
    index["speech"] = scan_speech(dos, out, copy=not args.no_copy)
    print("  %d WAV, %s" % (index["speech"]["count"], clock(index["speech"]["total_seconds"])))

    print("== efeitos (SOUND) ==")
    index["sound_banks"] = extract_sound_banks(dos, out)
    print("  %d bancos, %d amostras" % (len(index["sound_banks"]),
                                        sum(b["samples"] for b in index["sound_banks"])))

    print("== FMV (FMV) ==")
    index["fmv"] = extract_fmv(dos, out)
    print("  %d filmes, %s de áudio" % (len(index["fmv"]),
                                        clock(sum(f["audio_seconds"] for f in index["fmv"]))))

    print("== MVE (SFADEMO) ==")
    sfa = dos / "SFADEMO" / "TRAILER.SFA"
    index["mve"] = parse_mve(sfa.read_bytes()) if sfa.is_file() else None
    if index["mve"]:
        print("  %d chunks, %d opcodes, %d quadros de vídeo" % (
            sum(index["mve"]["chunks"].values()), sum(index["mve"]["opcodes"].values()),
            index["mve"]["video_frames"]))

    print("== DATA.DAT ==")
    dat = dos / "SFADEMO" / "DATA.DAT"
    index["data_dat"] = parse_data_dat(dat.read_bytes()) if dat.is_file() else None

    print("== níveis (DOS/WIN95) ==")
    index["levels"] = scan_levels(dos)
    for sub in ("DOS", "WIN95"):
        if sub in index["levels"]:
            print("  %s: %d .LVL" % (sub, index["levels"][sub]["count"]))

    index_path = out / "index.json"
    index_path.write_text(json.dumps(index, ensure_ascii=False, indent=1), encoding="utf-8")
    report_path = out / "report.md"
    report_path.write_text(build_report(index), encoding="utf-8")
    print("== pronto: %s, %s ==" % (index_path, report_path))
    return 0


if __name__ == "__main__":
    sys.exit(main())
