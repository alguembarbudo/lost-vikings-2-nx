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
                8-bit mono 22050 Hz embutida em blocos. O vídeo é
                decodificado para validar o stream e gerar folhas de contato.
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
import zlib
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
        "named_by_text": 0,
        "speakers": {},
        "files": [],
    }
    if not src.is_dir():
        return result
    formats = Counter()
    layouts = Counter()
    speakers = Counter()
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
        # nome no padrão <id do texto><personagens>.WAV (ex. 100B, 262BESO)
        m = re.match(r"^(\d+)([A-Z]+)$", wav_path.stem, re.I)
        text_id = int(m.group(1)) if m else None
        speaker = m.group(2).upper() if m else None
        if speaker:
            speakers[speaker] += 1
        result["count"] += 1
        result["total_seconds"] += seconds
        result["pcm_bytes"] += len(pcm)
        if text_id is not None:
            result["named_by_text"] += 1
        result["files"].append({
            "file": wav_path.name,
            "bytes": len(data),
            "seconds": round(seconds, 3),
            "sha256": sha256(pcm),
            "text_id": text_id,
            "speaker": speaker,
        })
        if copy:
            dst = out / "speech" / wav_path.name
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(wav_path, dst)
            result["copied"] += 1
    result["total_seconds"] = round(result["total_seconds"], 2)
    result["formats"] = dict(formats)
    result["chunk_layouts"] = dict(layouts)
    result["speakers"] = dict(speakers)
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

# padrões de preenchimento do codec de vídeo VB (tabela do FFmpeg vb.c)
VB_PATTERNS = [
    0x0660, 0xFF00, 0xCCCC, 0xF000, 0x8888, 0x000F, 0x1111, 0xFEC8,
    0x8CEF, 0x137F, 0xF731, 0xC800, 0x008C, 0x0013, 0x3100, 0xCC00,
    0x00CC, 0x0033, 0x3300, 0x0FF0, 0x6666, 0x00F0, 0x0F00, 0x2222,
    0x4444, 0xF600, 0x8CC8, 0x006F, 0x1331, 0x318C, 0xC813, 0x33CC,
    0x6600, 0x0CC0, 0x0066, 0x0330, 0xF900, 0xC88C, 0x009F, 0x3113,
    0x6000, 0x0880, 0x0006, 0x0110, 0xCC88, 0xFC00, 0x00CF, 0x88CC,
    0x003F, 0x1133, 0x3311, 0xF300, 0x6FF6, 0x0603, 0x08C6, 0x8C63,
    0xC631, 0x6310, 0xC060, 0x0136, 0x136C, 0x36C8, 0x6C80, 0x324C,
]


def decode_vb_frame(width, height, prev, framedata, offset=0):
    """Decodifica um quadro VBV1 (blocos de 4x4) sobre o quadro anterior.

    Retorna (quadro, bytes_consumidos). Porta fiel do decodificador
    ``vb.c`` do FFmpeg (LGPL): a cada 4 blocos lê um byte de tipos (2 bits
    por bloco): 0 = copiar do quadro anterior, 1 = cru/movimento,
    2 = preencher, 3 = padrão.
    """
    cur = bytearray(width * height)
    g = 0
    blocks = (width >> 2) * (height >> 2)
    pend = len(prev)
    prevpos = offset
    curpos = 0
    blk2 = 0
    blocktypes = 0
    for blk in range(blocks):
        if not (blk & 3):
            blocktypes = framedata[g]
            g += 1
        mode = blocktypes & 0xC0
        if mode == 0x00:  # copiar do quadro anterior
            for y in range(4):
                src = prevpos + y * width
                if 0 <= src and src + 4 <= pend:
                    cur[curpos + y * width:curpos + y * width + 4] = prev[src:src + 4]
                else:
                    cur[curpos + y * width:curpos + y * width + 4] = b"\0\0\0\0"
        elif mode == 0x40:
            t = framedata[g]
            g += 1
            if t == 0:  # bloco cru
                for y in range(4):
                    cur[curpos + y * width:curpos + y * width + 4] = framedata[g:g + 4]
                    g += 4
            else:  # compensação de movimento
                x = ((t & 0xF) ^ 8) - 8
                y = ((t >> 4) ^ 8) - 8
                delta = x + y * width
                for yy in range(4):
                    src = prevpos + delta + yy * width
                    if 0 <= src and src + 4 <= pend:
                        cur[curpos + yy * width:curpos + yy * width + 4] = prev[src:src + 4]
                    else:
                        cur[curpos + yy * width:curpos + yy * width + 4] = b"\0\0\0\0"
        elif mode == 0x80:  # preencher
            t = framedata[g]
            g += 1
            for y in range(4):
                cur[curpos + y * width:curpos + y * width + 4] = bytes([t]) * 4
        else:  # padrão
            t = framedata[g]
            g += 1
            pattype = t >> 6
            pattern = VB_PATTERNS[t & 0x3F]
            if pattype == 0:
                a = framedata[g]
                b = framedata[g + 1]
                g += 2
                for yy in range(4):
                    for xx in range(4):
                        cur[curpos + xx + yy * width] = b if (pattern & 1) else a
                        pattern >>= 1
            elif pattype in (1, 2):
                if pattype == 1:
                    pattern = (~pattern) & 0xFFFF
                a = framedata[g]
                g += 1
                for yy in range(4):
                    for xx in range(4):
                        src = prevpos + xx + yy * width
                        if (pattern & 1) and 0 <= src < pend:
                            cur[curpos + xx + yy * width] = prev[src]
                        else:
                            cur[curpos + xx + yy * width] = a
                        pattern >>= 1
            else:
                raise ValueError("opcode de padrão inválido no bloco %d" % blk)
        blocktypes = (blocktypes << 2) & 0xFF
        curpos += 4
        prevpos += 4
        blk2 += 1
        if blk2 == (width >> 2):
            blk2 = 0
            curpos += width * 3
            prevpos += width * 3
    return cur, g


def write_png(path, width, height, rgb):
    """Grava um PNG RGB (8 bits) usando só a biblioteca padrão."""
    raw = b"".join(b"\x00" + rgb[y * width * 3:(y + 1) * width * 3] for y in range(height))

    def chunk(tag, payload):
        return (struct.pack(">I", len(payload)) + tag + payload
                + struct.pack(">I", zlib.crc32(tag + payload) & 0xFFFFFFFF))

    png = (b"\x89PNG\r\n\x1a\n"
           + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
           + chunk(b"IDAT", zlib.compress(raw, 9))
           + chunk(b"IEND", b""))
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(png)


def vb_palette_to_rgb(palette):
    """Paleta VGA de 6 bits (0..63) expandida para 8 bits."""
    peak = max(palette)
    if peak <= 63:
        return bytes(v * 255 // 63 for v in palette)
    return bytes(palette)


def render_vb_frames(items, width, height, scale=2):
    """Monta uma folha de contato (3 colunas) com pares (quadro, paleta)."""
    tw = width // scale
    th = height // scale
    cols = 3
    rows = (len(items) + cols - 1) // cols
    sheet_w = cols * tw
    sheet_h = rows * th
    sheet = bytearray(sheet_w * sheet_h * 3)
    for n, (frame, palette) in enumerate(items):
        rgbpal = vb_palette_to_rgb(palette)
        ox = (n % cols) * tw
        oy = (n // cols) * th
        for y in range(th):
            src = y * scale * width
            dst = ((oy + y) * sheet_w + ox) * 3
            for x in range(tw):
                idx = frame[src + x * scale]
                sheet[dst:dst + 3] = rgbpal[idx * 3:idx * 3 + 3]
                dst += 3
    return sheet_w, sheet_h, bytes(sheet)


def parse_vb(data, frames_dir=None, frame_step=0):
    """Decodifica um .VB (SIFF/VBV1).

    VBHD (32 B): versão u16, largura u16, altura u16, x u16, y u16,
                 quadros u16, bits de áudio u8, flags de áudio u8, taxa u16,
                 16 B reservados.
    BODY: blocos [u32 tamanho (inclui o preâmbulo de 6 B), u16 flags, partes].
    flags: bit0 = vetor de movimento global (2 words com sinal);
           bit2 = áudio ([u32 tam][PCM]); bit3 = vídeo ([u32 tam][dados]);
           bit4 = paleta ([u32 tam][início u8, nº u8, RGB...]);
           bit5 = duração u16; bit7 = marcador sem payload.
    Os tamanhos das partes incluem os próprios u32.
    """
    if data[:4] != b"SIFF" or data[8:12] != b"VBV1" or data[12:16] != b"VBHD":
        raise ValueError("não é um SIFF/VBV1/VBHD")
    (version, width, height, xoff, yoff, frames, abits, aflags, rate) = \
        struct.unpack_from("<HHHHHHBBH", data, 0x14)
    body_size = u32be(data, 0x38)
    body = data[0x3C:0x3C + body_size]

    # 1) separa as partes de cada bloco
    descriptors = []
    pos = 0
    while pos + 6 <= len(body):
        bsize, bflags = struct.unpack_from("<IH", body, pos)
        if bsize < 6 or pos + bsize > len(body):
            raise ValueError("bloco inválido em %d" % pos)
        p = pos + 6
        end = pos + bsize
        desc = {"flags": bflags, "field": None, "audio": None,
                "video": None, "palette": None, "duration": None}
        if bflags & 1:
            desc["field"] = struct.unpack_from("<hh", body, p)
            p += 4
        if bflags & 4:
            size = u32le(body, p)
            desc["audio"] = body[p + 4:p + size]
            p += size
        if bflags & 8:
            size = u32le(body, p)
            desc["video"] = body[p + 4:p + size]
            p += size
        if bflags & 16:
            size = u32le(body, p)
            desc["palette"] = body[p + 4:p + size]
            p += size
        if bflags & 32:
            desc["duration"] = u16le(body, p)
            p += 2
        if p != end:
            raise ValueError("bloco %d com %d bytes não consumidos" % (len(descriptors), end - p))
        descriptors.append(desc)
        pos = end
    if pos != len(body):
        raise ValueError("sobraram %d bytes no BODY" % (len(body) - pos))

    # 2) agrega áudio, paleta e vídeo (decodificando os quadros)
    audio = b"".join(desc["audio"] for desc in descriptors if desc["audio"])
    video_total = sum(1 for desc in descriptors if desc["video"] is not None)
    duration_ms = sum(desc["duration"] for desc in descriptors if desc["duration"])
    flags_count = Counter("0x%02x" % desc["flags"] for desc in descriptors)
    extra_fields = ["%d,%d" % desc["field"] for desc in descriptors if desc["field"]]

    palette = bytearray(768)
    prev = bytearray(width * height)
    max_index = 0
    stream_ok = True
    palette_entries = 0
    wanted = {k * video_total // 6 for k in range(6)} if video_total else set()
    snapshots = {}
    frame_idx = 0
    for desc in descriptors:
        if desc["palette"] is not None:
            start = desc["palette"][0]
            count = ((desc["palette"][1] - 1) & 0xFF) + 1
            for k in range(count):
                i = start + k
                if i > 255:
                    break
                palette[i * 3:i * 3 + 3] = desc["palette"][2 + 3 * k:5 + 3 * k]
            palette_entries += count
        if desc["video"] is None:
            continue
        offset = 0
        if desc["field"]:
            offset = desc["field"][0] + desc["field"][1] * width
        frame, used = decode_vb_frame(width, height, prev, desc["video"], offset)
        if used != len(desc["video"]):
            stream_ok = False
        max_index = max(max_index, max(frame))
        if frame_idx in wanted:
            snapshots[frame_idx] = (bytes(frame), bytes(palette))
        if frames_dir is not None and frame_step and frame_idx % frame_step == 0:
            rgb = vb_palette_to_rgb(palette)
            rgb_frame = bytearray(width * height * 3)
            for i, v in enumerate(frame[:width * height]):
                rgb_frame[i * 3:i * 3 + 3] = rgb[v * 3:v * 3 + 3]
            write_png(frames_dir / ("frame_%04d.png" % frame_idx), width, height, bytes(rgb_frame))
        prev = frame
        frame_idx += 1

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
        "blocks": len(descriptors),
        "video_blocks": video_total,
        "block_flags": dict(flags_count),
        "audio_bytes": len(audio),
        "audio_seconds": round(len(audio) / rate, 2) if rate else 0.0,
        "palette_bytes": sum(len(desc["palette"]) for desc in descriptors if desc["palette"]),
        "palette_entries": palette_entries,
        "duration_ms": duration_ms,
        "fps": round(1000.0 * len(descriptors) / duration_ms, 2) if duration_ms else None,
        "extra_fields_sample": extra_fields[:8],
        "video_frames_decoded": frame_idx,
        "video_stream_exact": stream_ok,
        "max_palette_index": max_index,
        "palette_is_6bit": max(palette) <= 63,
        "audio": audio,
        "_snapshots": snapshots,
        "_palette": bytes(palette),
    }


def extract_fmv(dos, out, frame_step=0):
    src = dos / "FMV"
    entries = []
    if not src.is_dir():
        return entries
    for vb_path in sorted(src.glob("*.VB")):
        frames_dir = out / "fmv" / "frames" / vb_path.stem.lower() if frame_step else None
        vb = parse_vb(vb_path.read_bytes(), frames_dir=frames_dir, frame_step=frame_step)
        entry = {k: v for k, v in vb.items() if not k.startswith("_") and k != "audio"}
        entry["file"] = vb_path.name
        if vb["audio"]:
            dst = out / "fmv" / (vb_path.stem.lower() + ".wav")
            write_wav(dst, vb["audio"], vb["rate"])
            entry["extracted_audio"] = dst.relative_to(out).as_posix()
        sheet = sorted(vb["_snapshots"].items())
        if sheet:
            items = [pair for _idx, pair in sheet]
            sheet_w, sheet_h, rgb = render_vb_frames(items, vb["width"], vb["height"])
            dst = out / "fmv" / (vb_path.stem.lower() + "_sheet.png")
            write_png(dst, sheet_w, sheet_h, rgb)
            entry["extracted_sheet"] = dst.relative_to(out).as_posix()
        if frames_dir is not None:
            entry["extracted_frames"] = frames_dir.relative_to(out).as_posix()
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
# níveis DOS: container DATA dos .LVL
# ---------------------------------------------------------------------------


def parse_lvl(data):
    """Lê o diretório nomeado de um .LVL do DOS (container 'DATA').

    O diretório fica antes do marcador 'RRLC', no fim do arquivo, com
    entradas contíguas de 8 bytes [id de 4 letras][u32 offset], precedidas
    por até 8 bytes zero de alinhamento. Os blocos conhecidos: MAPD (mapa),
    MOBD (objetos móveis), CPLC (paleta), BOXD e RECD.
    """
    if data[:4] != b"DATA":
        raise ValueError("não é um LVL DATA")
    rrlc = data.rfind(b"RRLC")
    if rrlc < 0:
        raise ValueError("sem RRLC")

    # Walk backward from the directory trailer. Unlike scanning every four
    # bytes in a broad window, this follows the observed 8-byte record layout
    # and cannot mistake a FourCC embedded in a level payload for a directory
    # entry. The observed files have zero padding immediately before RRLC.
    pos = rrlc - 8
    while pos >= 0 and data[pos:pos + 8] == b"\0" * 8:
        pos -= 8

    entries = []
    while pos >= 0 and pos + 8 <= rrlc:
        cid = data[pos:pos + 4]
        off = u32le(data, pos + 4)
        if not (cid.isalpha() and cid.isupper() and off < len(data)):
            break
        entries.append({
            "name": cid.decode("ascii"),
            "offset": off,
            "directory_pos": pos,
        })
        pos -= 8

    entries.reverse()
    if not entries:
        raise ValueError("diretório nomeado não encontrado antes de RRLC")
    chunks = {}
    for entry in entries:
        chunks.setdefault(entry["name"], entry["offset"])
    return {
        "bytes": len(data),
        "rrlc_pos": rrlc,
        "directory_entries": entries,
        "chunks": chunks,
    }


def scan_dos_levels(dos):
    folder = dos / "DOS"
    levels = []
    if not folder.is_dir():
        return levels
    for lvl_path in sorted(folder.glob("*.LVL")):
        info = parse_lvl(lvl_path.read_bytes())
        info["file"] = lvl_path.name
        levels.append(info)
    return levels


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
    if speech.get("speakers"):
        add("- Nomes no padrão `<id do texto><personagens>.WAV`: %d arquivos casam com ids de texto; "
            "falas por personagem: %s." % (
                speech["named_by_text"],
                ", ".join("%s: %d" % kv for kv in sorted(speech["speakers"].items()))))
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
        decoded = sum(f["video_frames_decoded"] for f in fmv)
        exact = all(f["video_stream_exact"] for f in fmv)
        add("- Vídeo VBV1 decodificado: %d quadros; stream consumido exatamente: %s."
            % (decoded, "sim" if exact else "não"))
        add("- Folhas de contato (6 quadros por filme) em `fmv/*_sheet.png`, cada quadro "
            "com a paleta vigente naquele momento.")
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
    parser.add_argument("--frame-step", type=int, default=0, metavar="N",
                        help="grava 1 PNG a cada N quadros dos FMVs (0 = só a folha de contato)")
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
    index["fmv"] = extract_fmv(dos, out, frame_step=args.frame_step)
    print("  %d filmes, %s de áudio, %d quadros de vídeo" % (
        len(index["fmv"]), clock(sum(f["audio_seconds"] for f in index["fmv"])),
        sum(f["video_frames_decoded"] for f in index["fmv"])))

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
    index["dos_levels"] = scan_dos_levels(dos)
    for sub in ("DOS", "WIN95"):
        if sub in index["levels"]:
            print("  %s: %d .LVL" % (sub, index["levels"][sub]["count"]))
    if index["dos_levels"]:
        ids = Counter()
        for lvl in index["dos_levels"]:
            ids.update(lvl["chunks"].keys())
        print("  DOS .LVL: %d arquivos, blocos: %s" % (
            len(index["dos_levels"]),
            ", ".join("%s:%d" % (k, v) for k, v in sorted(ids.items()))))

    index_path = out / "index.json"
    index_path.write_text(json.dumps(index, ensure_ascii=False, indent=1), encoding="utf-8")
    report_path = out / "report.md"
    report_path.write_text(build_report(index), encoding="utf-8")
    print("== pronto: %s, %s ==" % (index_path, report_path))
    return 0


if __name__ == "__main__":
    sys.exit(main())
