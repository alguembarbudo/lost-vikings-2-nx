import importlib.util
import sys
from pathlib import Path
p=Path(__file__).with_name("snes65816_disasm.py")
spec=importlib.util.spec_from_file_location("disasm",p)
d=importlib.util.module_from_spec(spec); sys.modules[spec.name]=d; spec.loader.exec_module(d)
assert all(len(r)==16 for r in d.OPS+d.MOD)
for opcode in range(256):
    image=bytearray(0x8000); image[0]=opcode
    ins=d.decode(d.LoRom(bytes(image)),0x80,0x8000,d.State())
    assert ins is not None and len(ins.raw) in (1,2,3,4),hex(opcode)
cases=[(0x00,8,8,"sig",2),(0x02,8,8,"sig",2),(0x42,8,8,"sig",2),
       (0xC2,8,8,"imm8",2),(0xE2,8,8,"imm8",2),(0xA9,16,8,"immM",3),
       (0xA2,8,16,"immX",3),(0x22,8,8,"long",4),(0x54,8,8,"block",3),
       (0xDC,8,8,"indlong",3),(0xFC,8,8,"absxind",3),(0x6C,8,8,"absind",3)]
for opcode,m,x,mode,size in cases:
    image=bytearray(0x8000); image[0]=opcode
    ins=d.decode(d.LoRom(bytes(image)),0x80,0x8000,d.State(m,x))
    assert (ins.mode,len(ins.raw))==(mode,size),(hex(opcode),ins.mode,len(ins.raw))
image=bytearray(0x8000); image[:3]=bytes([0x80,0x02,0xEA])
rom=d.LoRom(bytes(image)); ins=d.decode(rom,0x80,0x8000,d.State())
assert ins.target==(0x80,0x8004)
assert rom.offset(0x80,0x8000)==0
for opcode,mode in ((0x6C,"absind"),(0x7C,"absxind"),(0xDC,"indlong"),(0xFC,"absxind")):
    image=bytearray(0x8000); image[0]=opcode; image[1:3]=b"\x00\x90"
    ins=d.decode(d.LoRom(bytes(image)),0x80,0x8000,d.State())
    assert ins.mode==mode and ins.target is None
print("PASS: all 256 opcodes; M/X immediate sizes; branch target; LoROM; indirect-flow guard")

# Addressing-mode regressions reported from BAC ROM inspection.
for opcode,mode,operand in (
    (0x84,"dp","$32"), (0x94,"dpx","$32,X"),
    (0x12,"ind","($03)"), (0x11,"indy","($03),Y"),
    (0x07,"indl","[$03]"), (0x17,"indly","[$03],Y"),
    (0x6C,"absind","($9032)"), (0x7C,"absxind","($9032,X)"),
    (0xDC,"indlong","[$9032]")):
    image=bytearray(0x8000); image[0]=opcode
    if opcode in (0x6C,0x7C,0xDC):
        image[1:3]=bytes([0x32,0x90])
    elif opcode in (0x84,0x94):
        image[1]=0x32
    else:
        image[1]=0x03
    ins=d.decode(d.LoRom(bytes(image)),0x80,0x8000,d.State())
    assert (ins.mode,ins.operand)==(mode,operand),(hex(opcode),ins.mode,ins.operand)
print("PASS: STY dp/dp,X and direct/absolute indirect operand syntax")


# Control-flow exploration follows direct calls/branches but stops at unknown M/X state.
image=bytearray(0x8000)
image[0:10]=bytes([0xE2,0x30,0xA9,0x11,0x20,0x10,0x80,0x80,0x01,0xEA])
image[0x10]=0x60
decoded,conflicts,unresolved=d.disassemble(bytes(image),[(0x80,0x8000)],d.State(),100,0)
assert (0x80,0x8002) in decoded and (0x80,0x8010) in decoded
assert decoded[(0x80,0x8002)].state.m==8
image=bytearray(0x8000); image[0]=0x28 # PLP
decoded,conflicts,unresolved=d.disassemble(bytes(image),[(0x80,0x8000)],d.State(),100,0)
assert len(decoded)==1 and unresolved and unresolved[0][1]=="PLP"
print("PASS: direct call/branch traversal and PLP state barrier")

# Direct-page references relevant to the $003E investigation. The encoded
# operand is not an absolute address unless D is independently proven zero.
for opcode, mode in ((0x86,"dp"), (0x85,"dp"), (0x84,"dp"),
                     (0x64,"dp"), (0xE6,"dp"), (0xC6,"dp"),
                     (0x06,"dp"), (0x16,"dpx"), (0x76,"dpx")):
    image=bytearray(0x8000); image[0:2]=bytes([opcode,0x3E])
    ins=d.decode(d.LoRom(bytes(image)),0x80,0x8000,d.State())
    assert ins.mode==mode and ins.raw[1]==0x3E,(hex(opcode),ins.mode,ins.raw)
print("PASS: direct-page operand references preserve D-relative semantics")


# WRAM banks must never alias LoROM offsets.
rom=d.LoRom(bytes(bytearray(0x8000)))
assert rom.offset(0x7E,0x8000) is None and rom.offset(0x7F,0x8000) is None
assert rom.offset(0x80,0x8000)==0 and rom.offset(0x00,0x8000)==0
print("PASS: WRAM banks rejected; valid LoROM mirrors retained")

# E=1 forces M=X=8; REP cannot clear either width bit in emulation mode.
image=bytearray(0x8000); image[:5]=bytes([0xC2,0x30,0xA9,0x12,0x60])
decoded,conflicts,unresolved=d.disassemble(bytes(image),[(0x80,0x8000)],d.State(8,8,1),100,0)
assert decoded[(0x80,0x8002)].raw==bytes([0xA9,0x12])
assert decoded[(0x80,0x8002)].state==d.State(8,8,1)
print("PASS: emulation-mode REP respects forced 8-bit M/X")

# A direct call's callee is explored, but caller fallthrough is a conservative barrier.
image=bytearray(0x8000); image[:7]=bytes([0x20,0x10,0x80,0xA9,0x34,0xEA,0xEA]); image[0x10:0x13]=bytes([0xC2,0x20,0x60])
decoded,conflicts,unresolved=d.disassemble(bytes(image),[(0x80,0x8000)],d.State(),100,0)
assert (0x80,0x8010) in decoded
assert (0x80,0x8003) not in decoded
assert any("caller fallthrough stopped" in message for _,_,message in unresolved)
print("PASS: direct-call target explored; unproven caller return state is not propagated")


# REP clears selected M/X bits only; unmasked bits preserve current widths in native mode.
for initial, opcode, mask, expected in (
    (d.State(8,16,0), 0xC2, 0x20, d.State(16,16,0)),  # REP M -> 16-bit M, X unchanged
    (d.State(16,8,0), 0xC2, 0x10, d.State(16,16,0)),  # REP X -> 16-bit X, M unchanged
    (d.State(16,16,0), 0xE2, 0x20, d.State(8,16,0)),  # SEP M -> 8-bit M, X unchanged
    (d.State(16,16,0), 0xE2, 0x10, d.State(16,8,0)),  # SEP X -> 8-bit X, M unchanged
):
    image=bytearray(0x8000); image[:3]=bytes([opcode,mask,0xEA])
    decoded,conflicts,unresolved=d.disassemble(bytes(image),[(0x80,0x8000)],initial,100,0)
    assert decoded[(0x80,0x8002)].state==expected,(initial,opcode,mask,decoded[(0x80,0x8002)].state)
print("PASS: native REP/SEP only alter selected M/X flags")

# E=1 forces both width flags to 8-bit even when REP targets just one flag.
for mask in (0x10,0x20,0x30):
    image=bytearray(0x8000); image[:3]=bytes([0xC2,mask,0xEA])
    decoded,conflicts,unresolved=d.disassemble(bytes(image),[(0x80,0x8000)],d.State(8,8,1),100,0)
    assert decoded[(0x80,0x8002)].state==d.State(8,8,1)
print("PASS: REP cannot clear M/X in emulation mode")


# XCE cannot propagate E without tracking the incoming Carry flag.
for opcode, name in ((0xFB, "XCE"), (0x28, "PLP")):
    image=bytearray(0x8000); image[0]=opcode; image[1]=0xEA
    decoded,conflicts,unresolved=d.disassemble(bytes(image),[(0x80,0x8000)],d.State(),100,0)
    assert len(decoded)==1 and unresolved and unresolved[0][1]==name,(name,decoded,unresolved)
print("PASS: XCE and PLP stop control-flow propagation at unknown processor state")

# REP/SEP also stop when E is unknown; width assumptions must not leak through.
image=bytearray(0x8000); image[:3]=bytes([0xC2,0x20,0xEA])
decoded,conflicts,unresolved=d.disassemble(bytes(image),[(0x80,0x8000)],d.State(8,8,None),100,0)
assert len(decoded)==1 and unresolved and "unknown E" in unresolved[0][2]
print("PASS: REP/SEP state update is blocked when E is unknown")

# Independent opcode-table cross-check corrections: TRB dp/abs and STA/STZ abs,X.
for opcode, mode, operand in (
    (0x14, "dp", "$32"),
    (0x1C, "abs", "$9032"),
    (0x9D, "absx", "$9032,X"),
    (0x9E, "absx", "$9032,X"),
):
    image=bytearray(0x8000); image[0]=opcode
    image[1:3]=bytes([0x32,0x90])
    ins=d.decode(d.LoRom(bytes(image)),0x80,0x8000,d.State())
    assert (ins.op,ins.mode,ins.operand)==(
        {0x14:"TRB",0x1C:"TRB",0x9D:"STA",0x9E:"STZ"}[opcode],mode,operand
    ),(hex(opcode),ins.op,ins.mode,ins.operand)
print("PASS: cross-checked TRB dp/abs and STA/STZ abs,X opcode modes")


# In row $40, JMP/EOR/LSR use absolute addressing; only $4F is long.
# Cross-check the $40/$50/$60/$70 JMP-family matrix against WDC Table 5-4:
# $4C JMP abs, $5C JML long, $6C JMP (abs), $7C JMP (abs,X).
for opcode, op, mode, size, operand in (
    (0x4C, "JMP", "abs", 3, "$9032"),
    (0x4D, "EOR", "abs", 3, "$9032"),
    (0x4E, "LSR", "abs", 3, "$9032"),
    (0x4F, "EOR", "long", 4, "$12:9032"),
    (0x5C, "JML", "long", 4, "$12:9032"),
    (0x6C, "JMP", "absind", 3, "($9032)"),
    (0x7C, "JMP", "absxind", 3, "($9032,X)"),
):
    image=bytearray(0x8000); image[0]=opcode
    image[1:4]=bytes([0x32,0x90,0x12])
    ins=d.decode(d.LoRom(bytes(image)),0x80,0x8000,d.State())
    assert (ins.op,ins.mode,len(ins.raw),ins.operand)==(
        op,mode,size,operand
    ),(hex(opcode),ins.op,ins.mode,len(ins.raw),ins.operand)
print("PASS: JMP/JML absolute, long, indirect, and indexed-indirect modes")

# EOR and LSR in the $50 row use absolute,X; $5F is EOR long,X.
for opcode, mode, size, operand in (
    (0x5D, "absx", 3, "$9032,X"),
    (0x5E, "absx", 3, "$9032,X"),
    (0x5F, "longx", 4, "$12:9032,X"),
):
    image=bytearray(0x8000); image[0]=opcode
    image[1:4]=bytes([0x32,0x90,0x12])
    ins=d.decode(d.LoRom(bytes(image)),0x80,0x8000,d.State())
    assert (ins.op,ins.mode,len(ins.raw),ins.operand)==(
        {0x5D:"EOR",0x5E:"LSR",0x5F:"EOR"}[opcode],mode,size,operand
    ),(hex(opcode),ins.op,ins.mode,len(ins.raw),ins.operand)
    if opcode in (0x5D,0x5E,0x5F):
        assert ins.target is None, "data addressing operand must not be treated as a control-flow target"

# Long absolute data access must not create CFG targets; JML/JSL do.
for opcode, op, mode, target in (
    (0x4F, "EOR", "long", None),
    (0x22, "JSL", "long", (0x12,0x9032)),
    (0x5C, "JML", "long", (0x12,0x9032)),
):
    image=bytearray(0x8000); image[0]=opcode
    image[1:4]=bytes([0x32,0x90,0x12])
    ins=d.decode(d.LoRom(bytes(image)),0x80,0x8000,d.State())
    assert (ins.op,ins.mode,ins.target)==(op,mode,target),(
        hex(opcode),ins.op,ins.mode,ins.target
    )
print("PASS: only long JML/JSL create absolute long control-flow targets")

# PER uses a relative displacement to push a computed address, not branch.
image=bytearray(0x8000); image[0]=0x62
image[1:3]=bytes([0x32,0x90])
ins=d.decode(d.LoRom(bytes(image)),0x80,0x8000,d.State())
assert (ins.op,ins.mode,ins.target,ins.flow)==("PER","rel16",None,"next"),(
    ins.op,ins.mode,ins.target,ins.flow
)
print("PASS: PER rel16 operand is not a control-flow target")
print("PASS: EOR/LSR abs,X and EOR long,X modes")
