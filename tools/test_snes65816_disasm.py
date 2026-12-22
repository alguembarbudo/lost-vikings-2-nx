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
       (0xDC,8,8,"indlong",3),(0xFC,8,8,"absxind",3),(0x6C,8,8,"ind",3)]
for opcode,m,x,mode,size in cases:
    image=bytearray(0x8000); image[0]=opcode
    ins=d.decode(d.LoRom(bytes(image)),0x80,0x8000,d.State(m,x))
    assert (ins.mode,len(ins.raw))==(mode,size),(hex(opcode),ins.mode,len(ins.raw))
image=bytearray(0x8000); image[:3]=bytes([0x80,0x02,0xEA])
rom=d.LoRom(bytes(image)); ins=d.decode(rom,0x80,0x8000,d.State())
assert ins.target==(0x80,0x8004)
assert rom.offset(0x80,0x8000)==0
for opcode,mode in ((0x6C,"ind"),(0x7C,"absxind"),(0xDC,"indlong"),(0xFC,"absxind")):
    image=bytearray(0x8000); image[0]=opcode; image[1:3]=b"\x00\x90"
    ins=d.decode(d.LoRom(bytes(image)),0x80,0x8000,d.State())
    assert ins.mode==mode and ins.target is None
print("PASS: all 256 opcodes; M/X immediate sizes; branch target; LoROM; indirect-flow guard")
