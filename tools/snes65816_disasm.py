#!/usr/bin/env python3
"""Conservative 65C816 control-flow disassembler for SNES LoROM images."""
import argparse
from collections import deque
from dataclasses import dataclass
from pathlib import Path
import sys

NAMES = """
BRK ORA COP ORA TSB ORA ASL ORA PHP ORA ASL PHD TSB ORA ASL ORA
BPL ORA ORA ORA TRB ORA ASL ORA CLC ORA INC TCS TRB ORA ASL ORA
JSR AND JSL AND BIT AND ROL AND PLP AND ROL PLD BIT AND ROL AND
BMI AND AND AND BIT AND ROL AND SEC AND DEC TSC BIT AND ROL AND
RTI EOR WDM EOR MVP EOR LSR EOR PHA EOR LSR PHK JMP EOR LSR EOR
BVC EOR EOR EOR MVN EOR LSR EOR CLI EOR PHY TCD JML EOR LSR EOR
RTS ADC PER ADC STZ ADC ROR ADC PLA ADC ROR RTL JMP ADC ROR ADC
BVS ADC ADC ADC STZ ADC ROR ADC SEI ADC PLY TDC JMP ADC ROR ADC
BRA STA BRL STA STY STA STX STA DEY BIT TXA PHB STY STA STX STA
BCC STA STA STA STY STA STX STA TYA STA TXS TXY STZ STA STZ STA
LDY LDA LDX LDA LDY LDA LDX LDA TAY LDA TAX PLB LDY LDA LDX LDA
BCS LDA LDA LDA LDY LDA LDX LDA CLV LDA TSX TYX LDY LDA LDX LDA
CPY CMP REP CMP CPY CMP DEC CMP INY CMP DEX WAI CPY CMP DEC CMP
BNE CMP CMP CMP PEI CMP DEC CMP CLD CMP PHX STP JML CMP DEC CMP
CPX SBC SEP SBC CPX SBC INC SBC INX SBC NOP XBA CPX SBC INC SBC
BEQ SBC SBC SBC PEA SBC INC SBC SED SBC PLX XCE JSR SBC INC SBC
"""
MODES = """
sig indx sig sr dp dp dp indl imp immM acc imp abs abs abs long
rel8 indy ind sry dp dpx dpx indly imp absy acc imp abs absx absx longx
abs indx long sr dp dp dp indl imp immM acc imp abs abs abs long
rel8 indy ind sry dpx dpx dpx indly imp absy acc imp absx absx absx longx
imp indx sig sr block dp dp indl imp immM acc imp abs abs abs long
rel8 indy ind sry block dpx dpx indly imp absy imp imp long absx absx longx
imp indx rel16 sr dp dp dp indl imp immM acc imp absind abs abs long
rel8 indy ind sry dpx dpx dpx indly imp absy imp imp absxind absx absx longx
rel8 indx rel16 sr dp dp dp indl imp immM imp imp abs abs abs long
rel8 indy ind sry dpx dpx dpy indly imp absy imp imp abs absx absx longx
immX indx immX sr dp dp dp indl imp immM imp imp abs abs abs long
rel8 indy ind sry dpx dpx dpy indly imp absy imp imp absx absx absy longx
immX indx imm8 sr dp dp dp indl imp immM imp imp abs abs abs long
rel8 indy ind sry dp dpx dpx indly imp absy imp imp indlong absx absx longx
immX indx imm8 sr dp dp dp indl imp immM imp imp abs abs abs long
rel8 indy ind sry abs dpx dpx indly imp absy imp imp absxind absx absx longx
"""
OPS=[r.split() for r in NAMES.strip().splitlines()]
MOD=[r.split() for r in MODES.strip().splitlines()]
assert all(len(r)==16 for r in OPS+MOD)

@dataclass(frozen=True)
class State:
    m:int=8
    x:int=8
    e:int=0  # 0=native, 1=emulation; this tool requires an explicit known mode

@dataclass
class Insn:
    bank:int; pc:int; offset:int; raw:bytes; op:str; mode:str
    operand:str; target:tuple|None; flow:str; state:State

class LoRom:
    def __init__(self,data,header=0):
        self.data=data; self.header=header
    def offset(self,bank,pc):
        if not 0x8000<=pc<=0xFFFF: return None
        if bank in (0x7E,0x7F):
            return None  # WRAM banks are not LoROM ROM addresses
        off=self.header+(bank&0x7F)*0x8000+(pc&0x7FFF)
        return off if off<len(self.data) else None

def decode(rom,bank,pc,state):
    off=rom.offset(bank,pc)
    if off is None: return None
    opbyte=rom.data[off]; op=OPS[opbyte>>4][opbyte&15]; mode=MOD[opbyte>>4][opbyte&15]
    sizes={"imp":1,"acc":1,"sig":2,"imm8":2,"indlong":3,"rel8":2,"rel16":3,
           "dp":2,"dpx":2,"dpy":2,"indx":2,"ind":2,"indy":2,"indl":2,"indly":2,
           "sr":2,"sry":2,"abs":3,"absind":3,"absx":3,"absy":3,"absxind":3,"long":4,"longx":4,"block":3}
    size=(2 if state.m==8 else 3) if mode=="immM" else (2 if state.x==8 else 3) if mode=="immX" else sizes.get(mode)
    if size is None: raise ValueError("unknown mode %s for opcode %02X"%(mode,opbyte))
    if off+size>len(rom.data): return None
    raw=rom.data[off:off+size]; tail=raw[1:]; val=int.from_bytes(tail,"little") if tail else 0
    operand=""; target=None
    if mode in ("rel8","rel16"):
        bits=8 if mode=="rel8" else 16; disp=val-(1<<bits) if val&(1<<(bits-1)) else val
        dest=(pc+size+disp)&0xFFFF; operand="$%04X (%+d)"%(dest,disp)
        if op in ("BRA","BRL","BCC","BCS","BEQ","BMI","BNE","BPL","BVC","BVS") and dest>=0x8000:
            target=(bank,dest)
    elif mode in ("long","longx"):
        suffix=",X" if mode=="longx" else ""
        operand="$%02X:%04X%s"%(tail[2],val&0xFFFF,suffix)
        if op in ("JML","JSL") and mode=="long" and val&0xFFFF>=0x8000:
            target=(tail[2],val&0xFFFF)
    elif mode=="block": operand="$%02X,$%02X"%(tail[1],tail[0])
    elif mode=="sig": operand="#$%02X"%val
    elif mode=="imp": operand=""
    elif mode=="acc": operand="A"
    elif mode.startswith("imm"): operand="#$%0*X"%((size-1)*2,val)
    elif mode in ("abs","absind","absx","absy","absxind","indlong"):
        if mode=="absind": operand="($%04X)"%val
        elif mode=="absxind": operand="($%04X,X)"%val
        elif mode=="indlong": operand="[$%04X]"%val
        else:
            suffix={"absx":",X","absy":",Y"}.get(mode,"")
            operand="$%04X%s"%(val,suffix)
        if op in ("JMP","JSR") and mode=="abs" and val>=0x8000:
            target=(bank,val)
    else:
        formats={"dp":"$%02X","dpx":"$%02X,X","dpy":"$%02X,Y",
                 "indx":"($%02X,X)","indy":"($%02X),Y","ind":"($%02X)",
                 "indl":"[$%02X]","indly":"[$%02X],Y",
                 "sr":"$%02X,S","sry":"($%02X,S),Y"}
        operand=formats[mode]%val
    flow="next"
    if op in ("RTS","RTL","RTI","STP","WAI","BRK","COP"): flow="stop"
    elif op in ("PLP","XCE"): flow="state-unknown"
    elif op in ("BRA","BRL"): flow="branch"
    elif op.startswith("B") and op not in ("BIT","BRK"): flow="cond"
    elif op in ("JMP","JML"): flow="jump" if mode in ("abs","long") else "indirect"
    elif op in ("JSR","JSL"): flow="call" if mode in ("abs","long") else "indirect-call"
    return Insn(bank,pc,off,raw,op,mode,operand,target,flow,state)

def disassemble(data,entries,initial,limit,header):
    rom=LoRom(data,header); todo=deque((b,p,initial) for b,p in entries)
    decoded={}; conflicts=[]; unresolved=[]
    while todo and len(decoded)<limit:
        bank,pc,state=todo.popleft()
        while len(decoded)<limit:
            key=(bank,pc)
            if rom.offset(bank,pc) is None: break
            if key in decoded:
                if decoded[key].state!=state: conflicts.append((key,decoded[key].state,state))
                break
            ins=decode(rom,bank,pc,state)
            if ins is None: break
            decoded[key]=ins; newstate=state
            if ins.op in ("REP","SEP"):
                mask=ins.raw[1]
                if state.e not in (0,1):
                    unresolved.append((key,ins.op,"REP/SEP with unknown E leaves M/X ambiguous"))
                    break
                # REP clears only selected status bits; SEP sets only selected
                # bits. Unmasked M/X retain their current native-mode widths.
                new_m = 8 if state.e==1 or (ins.op=="SEP" and mask&0x20) else 16 if ins.op=="REP" and mask&0x20 else state.m
                new_x = 8 if state.e==1 or (ins.op=="SEP" and mask&0x10) else 16 if ins.op=="REP" and mask&0x10 else state.x
                newstate=State(new_m,new_x,state.e)
            fall=(bank,pc+len(ins.raw)) if pc+len(ins.raw)<=0xFFFF else None
            if ins.flow in ("branch","cond"):
                if ins.target: todo.append((*ins.target,newstate))
                elif ins.flow=="branch": unresolved.append((key,ins.op,ins.operand))
                if ins.flow=="branch" or fall is None: break
                bank,pc=fall; state=newstate; continue
            if ins.flow in ("jump","call"):
                if ins.target: todo.append((*ins.target,newstate))
                else: unresolved.append((key,ins.op,ins.operand))
                if ins.flow=="jump": break
                # Without a proven callee summary, its return may change M/X.
                # Explore the callee target, but do not decode caller fallthrough.
                unresolved.append((key,ins.op,"caller fallthrough stopped: callee M/X preservation is unproven"))
                break
            elif ins.flow in ("indirect","indirect-call"):
                unresolved.append((key,ins.op,ins.operand))
                if ins.flow=="indirect": break
            elif ins.flow=="state-unknown":
                unresolved.append((key,ins.op,"M/X/E state becomes unknown"))
                break
            elif ins.flow=="stop": break
            if fall is None: break
            bank,pc=fall; state=newstate
    return decoded,conflicts,unresolved

def parse_cpu(value):
    parts=value.replace("$","").replace(":"," ").split()
    if len(parts)!=2: raise argparse.ArgumentTypeError("use BANK:ADDR, ex. 80:CC00")
    try: bank,pc=(int(v,16) for v in parts)
    except ValueError: raise argparse.ArgumentTypeError("invalid hex address")
    if not 0<=bank<=255 or not 0x8000<=pc<=0xFFFF: raise argparse.ArgumentTypeError("LoROM CPU address must be $8000-$FFFF")
    return bank,pc

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("rom",type=Path); ap.add_argument("--entry",action="append",type=parse_cpu,required=True)
    ap.add_argument("--m",type=int,choices=(8,16),default=8); ap.add_argument("--x",type=int,choices=(8,16),default=8)
    ap.add_argument("--e",type=int,choices=(0,1),default=0,help="CPU mode: 0=native, 1=emulation (must be known; default native)")
    ap.add_argument("--header-bytes",type=int,default=0); ap.add_argument("--max-instructions",type=int,default=20000)
    ap.add_argument("--xref",action="append",default=[]); ap.add_argument("--xref-dp",action="append",default=[], help="find direct-page operand references (does not assume D=0)"); ap.add_argument("--out",type=Path)
    a=ap.parse_args(); data=a.rom.read_bytes()
    decoded,conflicts,unresolved=disassemble(data,a.entry,State(8,8,1) if a.e==1 else State(a.m,a.x,0),a.max_instructions,a.header_bytes)
    lines=["65C816 LoROM disassembly: %s"%a.rom,"size=0x%X header=%d decoded=%d"%(len(data),a.header_bytes,len(decoded)),
           "entries="+", ".join("%02X:%04X"%x for x in a.entry),""]
    for i in sorted(decoded.values(),key=lambda x:x.offset):
        raw=" ".join("%02X"%v for v in i.raw)
        lines.append("%02X:%04X  %-11s %-4s %-22s ; E=%d M=%d X=%d file+0x%X"%
                     (i.bank,i.pc,raw,i.op,i.operand,i.state.e,i.state.m,i.state.x,i.offset))
    if a.xref:
        wanted={int(x.replace("$",""),16) for x in a.xref}; hits=[]
        for i in decoded.values():
            if i.mode in ("abs","absx","absy","absxind") and int.from_bytes(i.raw[1:3],"little") in wanted: hits.append(i)
        lines += ["","REACHABLE ABSOLUTE REFERENCES"]
        lines += ["%02X:%04X  %s %s bytes=%s"%(i.bank,i.pc,i.op,i.operand,i.raw.hex(" ").upper()) for i in sorted(hits,key=lambda x:x.offset)]
        lines.append("matches=%d / decoded=%d"%(len(hits),len(decoded)))
    if a.xref_dp:
        wanted={int(x.replace("$",""),16) for x in a.xref_dp}
        if any(not 0 <= value <= 0xFF for value in wanted):
            ap.error("--xref-dp values must be 00..FF")
        dp_modes={"dp","dpx","dpy","indx","ind","indy","indl","indly"}
        hits=[i for i in decoded.values()
              if i.mode in dp_modes and len(i.raw)>=2 and i.raw[1] in wanted]
        lines += ["","REACHABLE DIRECT-PAGE OPERAND REFERENCES",
                  "NOTE: listed byte is the encoded DP operand; effective address is D+operand. D is not inferred."]
        lines += ["%02X:%04X  %-4s %-22s DP operand=$%02X bytes=%s"%(i.bank,i.pc,i.op,i.operand,i.raw[1],i.raw.hex(" ").upper()) for i in sorted(hits,key=lambda x:x.offset)]
        lines.append("matches=%d / decoded=%d"%(len(hits),len(decoded)))
    lines += ["","STATE CONFLICTS (%d)"%len(conflicts)]
    lines += ["%02X:%04X %s vs %s"%(k[0],k[1],s1,s2) for k,s1,s2 in conflicts]
    lines += ["","UNRESOLVED FLOW / STATE BARRIERS (%d)"%len(unresolved)]
    lines += ["%02X:%04X %s %s"%(k[0],k[1],op,arg) for k,op,arg in unresolved]
    output="\n".join(lines)+"\n"
    if a.out: a.out.write_text(output,encoding="utf-8",newline="\n")
    else: sys.stdout.write(output)

if __name__=="__main__": main()
