"""Désassemble PES5.exe (x86) à partir d'une adresse : python -I tools/scripts/disasm_at.py 0x4063E0 [nb]"""
import sys
import pefile
from capstone import Cs, CS_ARCH_X86, CS_MODE_32
pe = pefile.PE("game/PES5.exe", fast_load=True)
base = pe.OPTIONAL_HEADER.ImageBase
va = int(sys.argv[1], 16)
n = int(sys.argv[2]) if len(sys.argv) > 2 else 80
data = pe.get_memory_mapped_image()[va - base: va - base + n * 16]
md = Cs(CS_ARCH_X86, CS_MODE_32)
for k, ins in enumerate(md.disasm(data, va)):
    if k >= n: break
    print(f"{ins.address:08X}  {ins.mnemonic:7s} {ins.op_str}")
    if ins.mnemonic == "ret" and len(sys.argv) <= 3: break
