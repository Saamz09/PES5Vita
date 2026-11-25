"""
Désassembleur minimal des shaders Direct3D 8 (vs.1.1 / ps.1.x) et des déclarations de
sommets, à partir des jetons bruts écrits par PES5_DUMP_SHADERS (work/pes5/shader_*).

Usage : python -I tools/scripts/vs11_disasm.py work/pes5/shader_vs_5
"""
import struct
import sys

OPS = {0: ("nop", 0), 1: ("mov", 2), 2: ("add", 3), 3: ("sub", 3), 4: ("mad", 4), 5: ("mul", 3), 6: ("rcp", 2),
       7: ("rsq", 2), 8: ("dp3", 3), 9: ("dp4", 3), 10: ("min", 3), 11: ("max", 3), 12: ("slt", 3), 13: ("sge", 3),
       14: ("exp", 2), 15: ("log", 2), 16: ("lit", 2), 17: ("dst", 3), 18: ("lrp", 4), 19: ("frc", 2),
       20: ("m4x4", 3), 21: ("m4x3", 3), 22: ("m3x4", 3), 23: ("m3x3", 3), 24: ("m3x2", 3),
       0x40: ("texcoord", 1), 0x41: ("texkill", 1), 0x42: ("tex", 1), 0x43: ("texbem", 2), 0x44: ("texbeml", 2),
       0x45: ("texreg2ar", 2), 0x46: ("texreg2gb", 2), 0x47: ("texm3x2pad", 2), 0x48: ("texm3x2tex", 2),
       0x49: ("texm3x3pad", 2), 0x4A: ("texm3x3tex", 2), 0x4C: ("texm3x3spec", 3), 0x4D: ("texm3x3vspec", 2),
       0x4E: ("expp", 2), 0x4F: ("logp", 2), 0x50: ("cnd", 4), 0x51: ("def", 5), 0x58: ("cmp", 4), 0x5A: ("dp2add", 4),
       0x52: ("texreg2rgb", 2), 0x53: ("texdp3tex", 2), 0x54: ("texm3x2depth", 2), 0x55: ("texdp3", 2),
       0x56: ("texm3x3", 2), 0x57: ("texdepth", 1), 0x59: ("bem", 3), 0x5B: ("phase", 0)}
VS_REG = {0: "r", 1: "v", 2: "c", 3: "a", 4: "o", 5: "oD", 6: "oT"}
PS_REG = {0: "r", 1: "v", 2: "c", 3: "t", 4: "o", 5: "oD", 6: "oT"}
RAST = {0: "oPos", 1: "oFog", 2: "oPts"}


def reg(tok, ps, dst):
    n, t = tok & 0x7FF, (tok >> 28) & 7
    name = (PS_REG if ps else VS_REG)[t]
    if not ps and t == 4:
        s = RAST.get(n, f"o{n}")
    elif not ps and t == 2 and tok & (1 << 13):
        s = f"c[a0.x + {n}]"
    else:
        s = f"{name}{n}"
    if dst:
        m = (tok >> 16) & 0xF
        if m != 0xF:
            s += "." + "".join(c for i, c in enumerate("xyzw") if m >> i & 1)
        mod = (tok >> 20) & 0xF
        if mod & 1: s += "_sat"
        return s
    sw = (tok >> 16) & 0xFF
    comps = "".join("xyzw"[(sw >> (2 * i)) & 3] for i in range(4))
    if comps != "xyzw":
        s += "." + (comps[0] if len(set(comps)) == 1 else comps)
    mod = (tok >> 24) & 0xF
    mods = {1: "-{}", 2: "{}_bias", 3: "-{}_bias", 4: "{}_bx2", 5: "-{}_bx2", 6: "1-{}", 7: "{}_x2", 8: "-{}_x2"}
    return mods.get(mod, "{}").format(s)


def disasm(code):
    ver = code[0]
    ps = (ver >> 16) == 0xFFFF
    out = [f"{'ps' if ps else 'vs'}.{(ver >> 8) & 0xFF}.{ver & 0xFF}"]
    i = 1
    while i < len(code):
        t = code[i]
        if t == 0x0000FFFF: break
        op = t & 0xFFFF
        if op == 0xFFFE:
            i += 1 + ((t >> 16) & 0x7FFF); continue
        name, n = OPS.get(op, (f"op{op:#x}", 0))
        if t & 0x40000000: name = "+" + name
        args = code[i + 1:i + 1 + n]
        if name.endswith("def"):
            vals = struct.unpack("<4f", struct.pack("<4I", *args[1:5]))
            out.append(f"  def {reg(args[0], ps, True)}, " + ", ".join(f"{v:g}" for v in vals))
        else:
            out.append(f"  {name} " + ", ".join(reg(a, ps, k == 0) for k, a in enumerate(args)))
        i += 1 + n
    return "\n".join(out)


TYPES = ["float1", "float2", "float3", "float4", "d3dcolor", "ubyte4", "short2", "short4"]


def decl(tokens):
    out, i = [], 0
    while i < len(tokens):
        t = tokens[i]
        if t == 0xFFFFFFFF: break
        kind = t >> 29
        if kind == 1: out.append(f"stream {t & 0xF}")
        elif kind == 2:
            if t & (1 << 28): out.append(f"  saut de {(t >> 16) & 0xF} dword(s)")
            else: out.append(f"  v{t & 0x1F} : {TYPES[(t >> 16) & 0xF]}")
        elif kind == 4:
            cnt, start = (t >> 25) & 0xF, t & 0x7F
            vals = struct.unpack(f"<{cnt * 4}f", struct.pack(f"<{cnt * 4}I", *tokens[i + 1:i + 1 + cnt * 4]))
            out.append(f"  constantes c{start}.. = {vals}")
            i += cnt * 4
        else: out.append(f"  jeton {t:#010x}")
        i += 1
    return "\n".join(out)


def main():
    base = sys.argv[1]
    try:
        d = open(base + ".decl", "rb").read()
        print(decl(struct.unpack(f"<{len(d) // 4}I", d)))
    except FileNotFoundError:
        pass
    c = open(base + ".code", "rb").read()
    print(disasm(struct.unpack(f"<{len(c) // 4}I", c)))


if __name__ == "__main__":
    main()
