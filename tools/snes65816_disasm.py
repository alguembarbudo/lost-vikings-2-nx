#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Desassemblador mínimo 65816 com rastreamento de fluxo a partir de entradas.

Uso:
    python tools/snes65816_disasm.py --rom ROM --entries 80CC04 80F041 80F2C0
    python tools/snes65816_disasm.py --self-test

Gera em --out (default build/disasm):
    listing.txt   desmontagem com endereço de CPU, bytes originais e texto
    calls.csv     grafo de chamadas (JSR/JSL/JMP)
    refs.csv      referências às tabelas auxiliares ($0DDF, $114F, $0368,
                  $036A, $1AD0..$1ADF), separando alcançadas de suspeitas
    report.md     resumo: regiões alcançáveis, conflitos de estado M/X e
                  imediatos decodificados com estado desconhecido

Regra de validação: uma sequência só entra em listing.txt se for alcançável a
partir das entradas informadas. Bytes que "decodificam" fora do fluxo não são
tratados como código - aparecem apenas em refs.csv como suspeitos.
"""
import argparse
import csv
import os

# ---------------------------------------------------------------------------
# tabela de opcodes: 256 entradas "MNEMONICO modo"
# ---------------------------------------------------------------------------

_GRID = """
BRK imm8sig ORA dpx     COP imm8sig ORA sr      TSB dp      ORA dp      ASL dp      ORA dpilong
PHP imp     ORA immM    ASL acc     PHD imp     TSB abs     ORA abs     ASL abs     ORA long
BPL rel8    ORA dpiny   ORA dpind   ORA sry     TRB dp      ORA dpx     ASL dpx     ORA dpilongy
CLC imp     ORA absy    INC acc     TCS imp     TRB abs     ORA absx    ASL absx    ORA longx
JSR abs     AND dpx     JSL long    AND sr      BIT dp      AND dp      ROL dp      AND dpilong
PLP imp     AND immM    ROL acc     PLD imp     BIT abs     AND abs     ROL abs     AND long
BMI rel8    AND dpiny   AND dpind   AND sry     BIT dpx     AND dpx     ROL dpx     AND dpilongy
SEC imp     AND absy    DEC acc     TSC imp     BIT absx    AND absx    ROL absx    AND longx
RTI imp     EOR dpx     WDM imm8sig EOR sr      MVP blkmove EOR dp      LSR dp      EOR dpilong
PHA imp     EOR immM    LSR acc     PHK imp     JMP abs     EOR abs     LSR abs     EOR long
BVC rel8    EOR dpiny   EOR dpind   EOR sry     MVN blkmove EOR dpx     LSR dpx     EOR dpilongy
CLI imp     EOR absy    PHY imp     TCD imp     JML long    EOR absx    LSR absx    EOR longx
RTS imp     ADC dpx     PER rel16   ADC sr      STZ dp      ADC dp      ROR dp      ADC dpilong
PLA imp     ADC immM    ROR acc     RTL imp     JMP indabs  ADC abs     ROR abs     ADC long
BVS rel8    ADC dpiny   ADC dpind   ADC sry     STZ dpx     ADC dpx     ROR dpx     ADC dpilongy
SEI imp     ADC absy    PLY imp     TDC imp     JMP indabsx ADC absx    ROR absx    ADC longx
BRA rel8    STA dpx     BRL rel16   STA sr      STY dp      STA dp      STX dp      STA dpilong
DEY imp     BIT immM    TXA imp     PHB imp     STY abs     STA abs     STX abs     STA long
BCC rel8    STA dpiny   STA dpind   STA sry     STY dpx     STA dpx     STX dpy     STA dpilongy
TYA imp     STA absy    TXS imp     TXY imp     STZ abs     STA absx    STZ absx    STA longx
LDY immX    LDA dpx     LDX immX    LDA sr      LDY dp      LDA dp      LDX dp      LDA dpilong
TAY imp     LDA immM    TAX imp     PLB imp     LDY abs     LDA abs     LDX abs     LDA long
BCS rel8    LDA dpiny   LDA dpind   LDA sry     LDY dpx     LDA dpx     LDX dpy     LDA dpilongy
CLV imp     LDA absy    TSX imp     TYX imp     LDY absx    LDA absx    LDX absy    LDA longx
CPY immX    CMP dpx     REP imm8    CMP sr      CPY dp      CMP dp      DEC dp      CMP dpilong
INY imp     CMP immM    DEX imp     WAI imp     CPY abs     CMP abs     DEC abs     CMP long
BNE rel8    CMP dpiny   CMP dpind   CMP sry     PEI dpind   CMP dpx     DEC dpx     CMP dpilongy
CLD imp     CMP absy    PHX imp     STP imp     JML indlong CMP absx    DEC absx    CMP longx
CPX immX    SBC dpx     SEP imm8    SBC sr      CPX dp      SBC dp      INC dp      SBC dpilong
INX imp     SBC immM    NOP imp     XBA imp     CPX abs     SBC abs     INC abs     SBC long
BEQ rel8    SBC dpiny   SBC dpind   SBC sry     PEA abs     SBC dpx     INC dpx     SBC dpilongy
SED imp     SBC absy    PLX imp     XCE imp     JSR indabsx SBC absx    INC absx    SBC longx
"""


def _parse_grid():
    text = " ".join(line.strip() for line in _GRID.strip().splitlines() if line.strip())
    tokens = text.split()
    table = []
    i = 0
    while i < len(tokens):
        mnem = tokens[i]
        mode = tokens[i + 1]
        table.append((mnem, mode))
        i += 2
    if len(table) != 256:
        raise ValueError("tabela de opcodes com %d entradas" % len(table))
    return table


OPCODES = _parse_grid()

# tamanho fixo do operando por modo (None = depende de M/X)
MODE_SIZE = {
    "imp": 0, "acc": 0, "immM": None, "immX": None, "imm8": 1, "imm8sig": 1,
    "dp": 1, "dpx": 1, "dpy": 1, "dpind": 1, "dpiny": 1, "dpilong": 1,
    "dpilongy": 1, "sr": 1, "sry": 1, "abs": 2, "absx": 2, "absy": 2,
    "indabs": 2, "indabsx": 2, "indlong": 2, "long": 3, "longx": 3,
    "rel8": 1, "rel16": 2, "blkmove": 2,
}

BRANCHES = {"BPL", "BMI", "BVC", "BVS", "BCC", "BCS", "BNE", "BEQ", "BRA", "BRL"}
RETURNS = {"RTS", "RTL", "RTI", "STP", "WAI"}
CALLS = {"JSR", "JSL"}
JUMPS = {"JMP", "JML"}
# tabelas auxiliares que queremos rastrear
AUX_TABLES = {
    0x0DDF: "$0DDF", 0x114F: "$114F", 0x0368: "$0368", 0x036A: "$036A",
}
for _i in range(14):
    AUX_TABLES[0x1AD0 + _i] = "$1AD%d" % _i if _i < 10 else "$1AD%X" % _i


# ---------------------------------------------------------------------------
# mapeamento LoROM
# ---------------------------------------------------------------------------

def rom_to_cpu(off):
    return ((0x80 + (off >> 15)) << 16) | (0x8000 + (off & 0x7FFF))


def cpu_to_rom(addr):
    return (((addr >> 16) & 0x7F) << 15) | (addr & 0x7FFF)


def fmt_addr(addr):
    return "%02X:%04X" % ((addr >> 16) & 0xFF, addr & 0xFFFF)


# ---------------------------------------------------------------------------
# desassemblador
# ---------------------------------------------------------------------------

class OutOfRom(Exception):
    """Leitura fora da imagem da ROM (ex.: salto para RAM ou banco inexistente)."""


class Disassembler:
    def __init__(self, rom, entries, default_m=None, default_x=None, conservative_calls=False):
        self.rom = rom
        self.entries = entries
        self.default_m = default_m
        self.default_x = default_x
        self.conservative_calls = conservative_calls
        self.listing = {}     # cpu -> dict
        self.state = {}       # cpu -> (m, x)
        self.conflicts = []   # (cpu, estado antigo, novo)
        self.calls = []       # (origem, destino, tipo)
        self.uncertain = []   # cpu de imediatos com M/X desconhecido

    # -- leitura -----------------------------------------------------------
    def read(self, addr, n):
        out = bytearray()
        bank = addr >> 16
        base = addr & 0xFFFF
        if bank in (0x7E, 0x7F):
            raise OutOfRom("%02X:%04X (WRAM)" % (bank, base))
        for i in range(n):
            off = base + i
            if off > 0xFFFF:
                off = 0x8000 + (off - 0x10000)
            rom_off = cpu_to_rom((bank << 16) | off)
            if rom_off >= len(self.rom):
                raise OutOfRom("%02X:%04X" % (bank, off))
            out.append(self.rom[rom_off])
        return bytes(out)

    # -- decodificação -----------------------------------------------------
    def decode(self, addr, m, x):
        op = self.read(addr, 1)[0]
        mnem, mode = OPCODES[op]
        size = MODE_SIZE[mode]
        uncertain = False
        if size is None:
            if mode == "immM":
                bits16 = (m == 0)
            else:
                bits16 = (x == 0)
            if m is None or x is None:
                bits16 = True
                uncertain = True
            size = 2 if bits16 else 1
        raw = self.read(addr, 1 + size)
        operand = raw[1:]
        val = 0
        for b in reversed(operand):
            val = (val << 8) | b
        text = self.format(addr, mnem, mode, operand, val, size)
        flow = "seq"
        target = None
        if mnem in BRANCHES:
            if size == 2:
                rel = val - 0x10000 if val > 0x7FFF else val
                target = (addr + 3 + rel) & 0xFFFFFF
            else:
                rel = val - 256 if val > 127 else val
                target = (addr + 2 + rel) & 0xFFFFFF
            flow = "jump" if mnem in ("BRA", "BRL") else "branch"
        elif mnem in RETURNS:
            flow = "return"
        elif mnem in CALLS:
            flow = "call"
            if mode == "long":
                target = val
            elif mode == "abs":
                target = (addr & 0xFF0000) | val
        elif mnem in JUMPS:
            flow = "jump"
            if mode == "long":
                target = val
            elif mode == "abs":
                target = (addr & 0xFF0000) | val
        elif mnem == "JML" and mode == "indlong":
            flow = "jump"
        return {
            "addr": addr, "op": op, "mnem": mnem, "mode": mode, "raw": raw,
            "text": text, "flow": flow, "target": target, "operand": val,
            "size": size, "uncertain": uncertain,
        }

    def format(self, addr, mnem, mode, operand, val, size):
        if mode == "imp":
            return mnem
        if mode == "acc":
            return mnem + " A"
        if mode in ("immM", "immX", "imm8", "imm8sig"):
            return "%s #$%0*X" % (mnem, size * 2, val)
        if mode == "rel8":
            rel = val - 256 if val > 127 else val
            return "%s $%06X" % (mnem, (addr + 2 + rel) & 0xFFFFFF)
        if mode == "rel16":
            rel = val - 0x10000 if val > 0x7FFF else val
            return "%s $%06X" % (mnem, (addr + 3 + rel) & 0xFFFFFF)
        if mode == "blkmove":
            return "%s $%02X,$%02X" % (mnem, operand[0], operand[1])
        if mode == "dp":
            return "%s $%02X" % (mnem, val)
        if mode == "dpx":
            return "%s $%02X,X" % (mnem, val)
        if mode == "dpy":
            return "%s $%02X,Y" % (mnem, val)
        if mode == "dpind":
            return "%s ($%02X)" % (mnem, val)
        if mode == "dpiny":
            return "%s ($%02X),Y" % (mnem, val)
        if mode == "dpilong":
            return "%s [$%02X]" % (mnem, val)
        if mode == "dpilongy":
            return "%s [$%02X],Y" % (mnem, val)
        if mode == "sr":
            return "%s $%02X,S" % (mnem, val)
        if mode == "sry":
            return "%s ($%02X,S),Y" % (mnem, val)
        if mode == "abs":
            return "%s $%04X" % (mnem, val)
        if mode == "absx":
            return "%s $%04X,X" % (mnem, val)
        if mode == "absy":
            return "%s $%04X,Y" % (mnem, val)
        if mode == "indabs":
            return "%s ($%04X)" % (mnem, val)
        if mode == "indabsx":
            return "%s ($%04X,X)" % (mnem, val)
        if mode == "indlong":
            return "%s [$%04X]" % (mnem, val)
        if mode == "long":
            return "%s $%06X" % (mnem, val)
        if mode == "longx":
            return "%s $%06X,X" % (mnem, val)
        return "%s ?" % mnem

    # -- rastreamento ------------------------------------------------------
    def trace(self):
        work = []
        for entry in self.entries:
            work.append((entry, self.default_m, self.default_x))
        while work:
            addr, m, x = work.pop()
            after_call = False
            while True:
                if addr in self.state:
                    if self.state[addr] != (m, x):
                        self.conflicts.append((addr, self.state[addr], (m, x)))
                    break
                self.state[addr] = (m, x)
                try:
                    ins = self.decode(addr, m, x)
                except OutOfRom:
                    break
                if after_call and ins["mode"] in ("immM", "immX"):
                    # uma chamada pode ter mudado M/X; o imediato vira incerto
                    ins["uncertain"] = True
                self.listing[addr] = ins
                if ins["uncertain"]:
                    self.uncertain.append(addr)
                # estado M/X
                if ins["mnem"] in ("REP", "SEP"):
                    bits = ins["operand"]
                    setbits = ins["mnem"] == "SEP"
                    if bits & 0x20:
                        m = 1 if setbits else 0
                    if bits & 0x10:
                        x = 1 if setbits else 0
                    after_call = False
                elif ins["mnem"] in ("PLP", "RTI", "XCE"):
                    m = x = None
                # fluxo
                nxt = (addr + len(ins["raw"])) & 0xFFFFFF
                if ins["flow"] == "seq":
                    addr = nxt
                elif ins["flow"] == "branch":
                    if ins["target"] is not None:
                        work.append((ins["target"], m, x))
                        self.calls.append((addr, ins["target"], "branch"))
                    addr = nxt
                elif ins["flow"] == "call":
                    if ins["target"] is not None:
                        work.append((ins["target"], m, x))
                        self.calls.append((addr, ins["target"], "call"))
                    if self.conservative_calls:
                        m = x = None  # a rotina chamada pode mudar M/X
                    after_call = True
                    addr = nxt
                elif ins["flow"] == "jump":
                    if ins["target"] is not None:
                        self.calls.append((addr, ins["target"], "jump"))
                        addr = ins["target"]
                        continue
                    break
                else:  # return
                    break

    # -- referências -------------------------------------------------------
    DP_MODES = {"dp", "dpx", "dpy", "dpind", "dpiny", "dpilong", "dpilongy", "sr", "sry"}

    def scan_refs(self):
        """Procura referências às tabelas auxiliares no fluxo alcançado.

        Modos absolutos são reportados como endereço absoluto; modos de
        direct page são reportados como DP (endereço efetivo = D + operando,
        que só coincide com a tabela se D for conhecido). Depois varre a ROM
        inteira pelos mesmos bytes de opcode+operando para marcar suspeitos.
        """
        reached = []
        for addr, ins in self.listing.items():
            if ins["mode"] in ("imp", "acc", "immM", "immX", "imm8", "imm8sig",
                               "rel8", "rel16", "blkmove"):
                continue
            table = AUX_TABLES.get(ins["operand"])
            if table is None:
                continue
            if ins["mode"] in self.DP_MODES:
                note = "DP (efetivo = D + 0x%02X)" % ins["operand"]
            else:
                note = "absoluto"
            reached.append({
                "cpu": fmt_addr(addr), "rom": "0x%06X" % cpu_to_rom(addr),
                "instr": ins["text"], "operand": "0x%04X" % ins["operand"],
                "table": table, "mode": ins["mode"], "note": note, "reached": "sim",
            })
        reached_set = {r["cpu"] for r in reached}
        suspects = []
        for op in range(256):
            mnem, mode = OPCODES[op]
            if mode in ("imp", "acc", "immM", "immX", "imm8", "imm8sig", "rel8",
                        "rel16", "blkmove") or mode in self.DP_MODES:
                continue
            size = MODE_SIZE[mode]
            if size is None:
                continue
            for table in AUX_TABLES:
                if size == 1:
                    pat = bytes((op, table & 0xFF))
                elif size == 2:
                    pat = bytes((op, table & 0xFF, table >> 8))
                else:
                    pat = bytes((op, table & 0xFF, table >> 8, 0))
                i = self.rom.find(pat)
                while i >= 0:
                    cpu = rom_to_cpu(i)
                    if fmt_addr(cpu) not in reached_set:
                        suspects.append({
                            "cpu": fmt_addr(cpu), "rom": "0x%06X" % i,
                            "instr": "%s %s" % (mnem, AUX_TABLES[table]),
                            "operand": "0x%04X" % table,
                            "table": AUX_TABLES[table], "mode": mode,
                            "note": "fora do fluxo",
                            "reached": "suspeito",
                        })
                    i = self.rom.find(pat, i + 1)
        return reached + suspects


# ---------------------------------------------------------------------------
# autoteste
# ---------------------------------------------------------------------------

SELF_TESTS = [
    # (bytes, m, x, texto esperado, tamanho)
    ((0xA9, 0x12), 1, 1, "LDA #$12", 2),
    ((0xA9, 0x34, 0x12), 0, 1, "LDA #$1234", 3),
    ((0xA2, 0x12), 1, 1, "LDX #$12", 2),
    ((0xA0, 0x34, 0x12), 1, 0, "LDY #$1234", 3),
    ((0xBD, 0xDF, 0x0D), 1, 1, "LDA $0DDF,X", 3),
    ((0x20, 0x41, 0xF0), 1, 1, "JSR $F041", 3),
    ((0x22, 0x00, 0x80, 0x8B), 1, 1, "JSL $8B8000", 4),
    ((0x5C, 0x00, 0x80, 0x8B), 1, 1, "JML $8B8000", 4),
    ((0x6B,), 1, 1, "RTL", 1),
    ((0xC2, 0x30), 1, 1, "REP #$30", 2),
    ((0xE2, 0x20), 1, 1, "SEP #$20", 2),
    ((0xBF, 0x34, 0x12, 0x80), 1, 1, "LDA $801234,X", 4),
    ((0x54, 0x12, 0x34), 1, 1, "MVN $12,$34", 3),
    ((0xF4, 0x34, 0x12), 1, 1, "PEA $1234", 3),
    ((0xFC, 0x34, 0x12), 1, 1, "JSR ($1234,X)", 3),
]


def self_test():
    rom = bytearray(0x8000)
    # coloca cada caso num offset conhecido e decodifica
    dis = Disassembler(bytes(rom), [])
    failures = 0
    for data, m, x, expected, size in SELF_TESTS:
        dis.rom = bytes(data) + bytes(0x8000 - len(data))
        ins = dis.decode(rom_to_cpu(0), m, x)
        ok = ins["text"] == expected and len(ins["raw"]) == size
        if not ok:
            failures += 1
        print("%s %-28s esperado %-28s (%d)  obtido %-28s (%d)" % (
            "ok  " if ok else "FALHA", " ".join("%02X" % b for b in data),
            expected, size, ins["text"], len(ins["raw"])))
    print("%d/%d testes ok" % (len(SELF_TESTS) - failures, len(SELF_TESTS)))
    return failures == 0


# ---------------------------------------------------------------------------
# main
# ---------------------------------------------------------------------------

def main():
    ap = argparse.ArgumentParser(description="Desassemblador mínimo 65816 com rastreamento de fluxo.")
    ap.add_argument("--rom", help="ROM SNES (LoROM)")
    ap.add_argument("--entries", nargs="*", default=["80CC04", "80F041", "80F2C0"],
                    help="endereços de CPU de entrada em hex (ex. 80CC04)")
    ap.add_argument("--out", default="build/disasm", help="diretório de saída")
    ap.add_argument("--conservative-calls", action="store_true",
                    help="marca M/X como desconhecido apos cada chamada (JSR/JSL)")
    ap.add_argument("--self-test", action="store_true", help="roda os testes de decodificação")
    args = ap.parse_args()

    if args.self_test:
        return 0 if self_test() else 1

    if not args.rom or not os.path.isfile(args.rom):
        ap.error("informe --rom (ou use --self-test)")
    rom = open(args.rom, "rb").read()
    entries = []
    for e in args.entries:
        e = e.replace(":", "")
        if len(e) == 6:
            entries.append(int(e, 16))
        elif len(e) == 4:
            entries.append(0x800000 | int(e, 16))
        else:
            ap.error("entrada inválida: %s" % e)

    dis = Disassembler(rom, entries, conservative_calls=args.conservative_calls)
    dis.trace()
    refs = dis.scan_refs()

    os.makedirs(args.out, exist_ok=True)

    # listing
    with open(os.path.join(args.out, "listing.txt"), "w", encoding="utf-8") as f:
        f.write("# entradas: %s\n" % ", ".join(fmt_addr(e) for e in entries))
        f.write("# M/X iniciais desconhecidos: imediatos assumem 16 bits quando incerto\n\n")
        last = None
        for addr in sorted(dis.listing):
            ins = dis.listing[addr]
            if last is not None and addr != last:
                f.write("\n")
            m, x = dis.state[addr]
            f.write("%s  %-12s %-30s ; M=%s X=%s%s\n" % (
                fmt_addr(addr), " ".join("%02X" % b for b in ins["raw"]), ins["text"],
                "?" if m is None else m, "?" if x is None else x,
                "  [imediato incerto]" if ins["uncertain"] else ""))
            last = addr + len(ins["raw"])

    # chamadas
    with open(os.path.join(args.out, "calls.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["origem", "destino", "tipo"])
        for src, dst, kind in sorted(dis.calls):
            w.writerow([fmt_addr(src), fmt_addr(dst), kind])

    # referências
    with open(os.path.join(args.out, "refs.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=["cpu", "rom", "instr", "operand", "table", "mode", "note", "reached"])
        w.writeheader()
        for r in refs:
            w.writerow(r)

    # relatório
    reached = [r for r in refs if r["reached"] == "sim"]
    suspects = [r for r in refs if r["reached"] != "sim"]
    lines = ["# Desmontagem 65816 - relatório", ""]
    lines.append("Entradas: %s" % ", ".join(fmt_addr(e) for e in entries))
    lines.append("")
    lines.append("- instruções decodificadas e alcançáveis: %d" % len(dis.listing))
    lines.append("- conflitos de estado M/X: %d" % len(dis.conflicts))
    lines.append("- imediatos com M/X desconhecido: %d" % len(dis.uncertain))
    lines.append("- chamadas/saltos registrados: %d" % len(dis.calls))
    lines.append("- referências às tabelas auxiliares: %d alcançadas, %d suspeitas"
                 % (len(reached), len(suspects)))
    lines.append("")
    lines.append("## Regiões alcançáveis")
    lines.append("")
    seen_banks = set()
    for entry in entries:
        bank = entry >> 16
        if bank in seen_banks:
            continue
        seen_banks.add(bank)
        region = [a for a in dis.listing if (a >> 16) == bank]
        if region:
            lines.append("- banco %02X: %04X..%04X (%d instruções)" % (
                bank, min(region) & 0xFFFF, max(region) & 0xFFFF, len(region)))
        else:
            lines.append("- banco %02X: nada alcançado" % bank)
    lines.append("")
    lines.append("## Referências alcançadas")
    lines.append("")
    for r in reached:
        lines.append("- %s %s (%s)" % (r["cpu"], r["instr"], r["table"]))
    lines.append("")
    lines.append("## Suspeitas (fora do fluxo alcançado)")
    lines.append("")
    for r in suspects[:40]:
        lines.append("- %s %s (%s)" % (r["cpu"], r["instr"], r["table"]))
    if len(suspects) > 40:
        lines.append("- ... e %d outras" % (len(suspects) - 40))
    lines.append("")
    lines.append("## Conflitos de estado M/X")
    lines.append("")
    for addr, old, new in dis.conflicts[:20]:
        lines.append("- %s: %s vs %s" % (fmt_addr(addr), old, new))
    open(os.path.join(args.out, "report.md"), "w", encoding="utf-8").write("\n".join(lines) + "\n")
    print("\n".join(lines))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
