#!/usr/bin/env python3
"""
inspect_pe.py : analyse d'un exécutable Windows (PE) en vue d'un port PS Vita
par recompilation statique (sur le modèle de repentogxm).

Le script ne fait que lire le fichier : il affiche un rapport et peut, en plus,
l'écrire en JSON.

Usage (Git Bash, après `source /c/Gxming/PS2VITA/env.sh`) :
    inspect_pe "/c/chemin/vers/PES5.exe"
    inspect_pe "/c/chemin/vers/PES5.exe" --json pes5-rapport.json
    inspect_pe "/c/chemin/vers/PES5.exe" --no-disasm      # plus rapide, sans statistiques de code
    inspect_pe "/c/chemin/vers/PES5.exe" --all-imports    # liste toutes les fonctions importées

Dépendances (déjà installées dans tools/venv) : pefile, capstone.
"""
from __future__ import annotations

import argparse
import datetime as dt
import hashlib
import json
import os
import re
import sys
import time
from collections import Counter

try:
    import pefile
except ImportError:
    sys.exit("pefile manquant. Installe-le avec : tools/venv/Scripts/python.exe -m pip install pefile capstone")

try:
    import capstone
except ImportError:  # l'analyse du code sera simplement sautée
    capstone = None


# ---------------------------------------------------------------------------
# Connaissances utilisées par l'analyse
# ---------------------------------------------------------------------------

LINKER_VERSIONS = {
    (5, 0): "Visual C++ 5 (1997)",
    (6, 0): "Visual C++ 6 (1998)",
    (7, 0): "Visual Studio .NET 2002",
    (7, 10): "Visual Studio .NET 2003",
    (8, 0): "Visual Studio 2005",
    (9, 0): "Visual Studio 2008",
    (10, 0): "Visual Studio 2010",
}

MACHINES = {0x14C: "x86 32 bits (i386)", 0x8664: "x86-64", 0x1C0: "ARM", 0xAA64: "ARM64"}
SUBSYSTEMS = {2: "application graphique (GUI)", 3: "console"}

VERSION_KEYS = [
    ("ProductName", "Produit"),
    ("CompanyName", "Éditeur"),
    ("FileVersion", "Version fichier"),
    ("ProductVersion", "Version produit"),
    ("OriginalFilename", "Nom d'origine"),
]

# Catégories de DLL importées. Tout ce qui n'est pas listé est classé « tiers ».
DLL_CATEGORIES = [
    ("Graphismes", re.compile(r"^(d3d8|d3d9|d3d10|d3d11|dxgi|ddraw|opengl32|glu32|d3dx8.*|d3dx9.*)\.dll$")),
    ("Entrées", re.compile(r"^(dinput|dinput8|xinput.*)\.dll$")),
    ("Son et vidéo", re.compile(r"^(dsound|winmm|msacm32|xaudio.*|x3daudio.*|mss32|binkw32|msvfw32|avifil32|quartz)\.dll$")),
    ("Réseau", re.compile(r"^(ws2_32|wsock32|wininet|winhttp|dplayx|dpnet|iphlpapi)\.dll$")),
    ("Runtime C/C++", re.compile(r"^(msvcrt|msvcr\d+d?|msvcp\d+d?|ucrtbase|vcruntime\d+|api-ms-win-crt-.*)\.dll$")),
    ("Système Windows", re.compile(
        r"^(kernel32|user32|gdi32|advapi32|shell32|ole32|oleaut32|comctl32|comdlg32|version|imm32|shlwapi|"
        r"ntdll|setupapi|rpcrt4|winspool|psapi|dbghelp|crypt32|secur32|wintrust|uxtheme|dwmapi|"
        r"cfgmgr32|powrprof|userenv|hid|api-ms-win-.*|ext-ms-.*)\.(dll|drv)$")),
]
THIRD_PARTY = "Bibliothèques tierces (middleware)"

# Fonctions importées qui disent quelque chose d'important pour le port.
KEY_FUNCTIONS = {
    "Direct3DCreate8": "Direct3D 8",
    "Direct3DCreate9": "Direct3D 9",
    "Direct3DCreate9Ex": "Direct3D 9Ex",
    "DirectDrawCreate": "DirectDraw",
    "DirectDrawCreateEx": "DirectDraw",
    "DirectInput8Create": "DirectInput 8",
    "DirectInputCreateA": "DirectInput (ancien)",
    "DirectSoundCreate": "DirectSound",
    "DirectSoundCreate8": "DirectSound 8",
    "XInputGetState": "XInput (manette Xbox)",
    "waveOutOpen": "son waveOut (winmm)",
    "mciSendStringA": "MCI (CD audio / vidéo)",
    "CreateThread": "threads",
    "_beginthreadex": "threads",
    "QueryPerformanceCounter": "chronométrage haute précision",
    "timeGetTime": "chronométrage (winmm)",
    "GetDriveTypeA": "interrogation des lecteurs",
    "GetVolumeInformationA": "lecture du nom de volume d'un disque",
    "DeviceIoControl": "accès bas niveau aux périphériques",
    "LoadLibraryA": "chargement dynamique de DLL",
    "LoadLibraryW": "chargement dynamique de DLL",
    "GetProcAddress": "résolution dynamique de fonctions",
}

# Indices de protection anticopie ou de compression : noms de sections connus...
SECTION_SIGNATURES = {
    ".securom": "SecuROM", ".cms_t": "SecuROM (ancien)", ".cms_d": "SecuROM (ancien)",
    "stxt371": "SafeDisc", "stxt774": "SafeDisc",
    ".sforce": "StarForce", ".sforce3": "StarForce",
    "upx0": "UPX", "upx1": "UPX", ".aspack": "ASPack", ".adata": "ASPack",
    ".themida": "Themida", ".winlice": "WinLicense", ".vmp0": "VMProtect", ".vmp1": "VMProtect",
    "pec2": "PECompact", ".enigma1": "Enigma Protector", ".petite": "Petite",
    ".nsp0": "NsPack", ".mpress1": "MPRESS",
}
# ... et chaînes caractéristiques (recherche insensible à la casse).
STRING_SIGNATURES = {
    b"securom": "SecuROM",
    b"safedisc": "SafeDisc",
    b"bog_ *90.0&!!": "SafeDisc",
    b"drvmgt.dll": "SafeDisc",
    b"secdrv.sys": "SafeDisc",
    b"starforce": "StarForce",
    b"protect.dll": "StarForce (protect.dll)",
    b"tagesprotection": "TAGES",
    b"laserlok": "LaserLock",
    b"themida": "Themida",
    b"upx!": "UPX",
    b"cd-cops": "CD-Cops",
    b"armadillo": "Armadillo",
}

# Instructions qui demandent un traitement particulier dans un port.
# (in/out/hlt/cli… sont volontairement ignorées : interdites en mode utilisateur,
# elles ne sortent du désassemblage linéaire que quand des données sont prises pour du code.)
SPECIAL_INSTRUCTIONS = {
    "rdtsc": "compteur de cycles, pour le chronométrage",
    "cpuid": "détection du processeur",
}

MM_RE = re.compile(r"\bmm[0-7]\b")
MEM_ABS_RE = re.compile(r"^[a-z]+ ptr \[0x([0-9a-f]+)\]$")
MEM_RIP_RE = re.compile(r"^[a-z]+ ptr \[rip ([+-]) 0x([0-9a-f]+)\]$")
DLL_STRING_RE = re.compile(rb"(?<![A-Za-z0-9_\-.])[A-Za-z0-9_\-.]{1,64}\.dll", re.IGNORECASE)

SCN_CODE, SCN_EXEC, SCN_READ, SCN_WRITE = 0x20, 0x20000000, 0x40000000, 0x80000000


def fmt(n: int) -> str:
    """Nombre au format français : 1 234 567."""
    return f"{n:,}".replace(",", " ")


# ---------------------------------------------------------------------------
# Analyse
# ---------------------------------------------------------------------------

def dll_category(name: str) -> str:
    for label, rx in DLL_CATEGORIES:
        if rx.match(name):
            return label
    return THIRD_PARTY


def section_name(s) -> str:
    return s.Name.rstrip(b"\x00").decode("latin-1")


def section_flags(s) -> str:
    c = s.Characteristics
    return ("R" if c & SCN_READ else "-") + ("W" if c & SCN_WRITE else "-") + ("X" if c & SCN_EXEC else "-")


def is_exec(s) -> bool:
    return bool(s.Characteristics & (SCN_EXEC | SCN_CODE))


def version_info(pe) -> dict:
    out = {}
    try:
        for fi in getattr(pe, "FileInfo", None) or []:
            for entry in fi if isinstance(fi, list) else [fi]:
                if getattr(entry, "Key", b"") == b"StringFileInfo":
                    for table in entry.StringTable:
                        for k, v in table.entries.items():
                            out[k.decode("utf-8", "replace")] = v.decode("utf-8", "replace")
    except Exception:  # ressources abîmées ou absentes : on s'en passe
        pass
    return out


def rich_builds(pe) -> list[int]:
    try:
        rich = pe.parse_rich_header()
    except Exception:
        return []
    if not rich or "values" not in rich:
        return []
    values = rich["values"]
    return sorted({values[i] & 0xFFFF for i in range(0, len(values) - 1, 2) if values[i] & 0xFFFF})


def collect_imports(pe) -> tuple[dict[str, list[str]], set[int]]:
    """Fonctions importées par DLL, et adresses des cases de la table d'imports (IAT)."""
    imports: dict[str, list[str]] = {}
    iat_slots: set[int] = set()
    for attr in ("DIRECTORY_ENTRY_IMPORT", "DIRECTORY_ENTRY_DELAY_IMPORT"):
        for entry in getattr(pe, attr, []) or []:
            dll = entry.dll.decode("latin-1").lower()
            names = imports.setdefault(dll, [])
            for imp in entry.imports:
                names.append(imp.name.decode("latin-1") if imp.name else f"#{imp.ordinal}")
                if imp.address:
                    iat_slots.add(imp.address)
    return imports, iat_slots


def memory_operand(addr: int, size: int, ops: str) -> int | None:
    """Adresse lue par `call/jmp [adresse]` (absolue en 32 bits, relative à RIP en 64 bits)."""
    m = MEM_ABS_RE.match(ops)
    if m:
        return int(m.group(1), 16)
    m = MEM_RIP_RE.match(ops)
    if m:
        disp = int(m.group(2), 16)
        return addr + size + (disp if m.group(1) == "+" else -disp)
    return None


def entry_loader_patch(pe, ep: int) -> dict | None:
    """Repère un point d'entrée détourné du type « push "x.dll" ; call [LoadLibraryA] ; jmp vrai_point_d_entrée »,
    tel que l'installent kitserver et d'autres chargeurs de mods (exe 32 bits)."""
    try:
        b = pe.get_data(ep, 16)
    except Exception:
        return None
    if len(b) < 16 or b[0] != 0x68 or b[5:7] != b"\xff\x15" or b[11] != 0xE9:
        return None
    base = pe.OPTIONAL_HEADER.ImageBase
    string_va = int.from_bytes(b[1:5], "little")
    real_entry = base + ep + 16 + int.from_bytes(b[12:16], "little", signed=True)
    try:
        dll = pe.get_string_at_rva(string_va - base).decode("latin-1")
    except Exception:
        dll = "?"
    return {"dll": dll, "real_entry_va": real_entry}


def analyse_code(pe, sections, is64: bool, iat_slots: set[int]) -> dict:
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64 if is64 else capstone.CS_MODE_32)
    md.skipdata = True
    image_base = pe.OPTIONAL_HEADER.ImageBase
    lo, hi = image_base, image_base + pe.OPTIONAL_HEADER.SizeOfImage

    n = data_bytes = x87 = mmx = sse = 0
    calls_direct = api_calls = calls_indirect = jmp_indirect = rets = 0
    special: Counter = Counter()
    targets: set[int] = set()
    started = time.time()

    for s in sections:
        data = s.get_data()
        if s.Misc_VirtualSize and s.Misc_VirtualSize < len(data):
            data = data[: s.Misc_VirtualSize]  # on ignore le remplissage de fin de section
        for addr, size, mn, ops in md.disasm_lite(data, image_base + s.VirtualAddress):
            if mn == ".byte":
                data_bytes += size
                continue
            n += 1
            if mn[0] == "f" and mn != "femms":
                x87 += 1
            elif "xmm" in ops:
                sse += 1
            elif "mm" in ops and MM_RE.search(ops):
                mmx += 1

            if mn == "call" or mn == "jmp":
                if ops.startswith("0x"):
                    if mn == "call":
                        calls_direct += 1
                        t = int(ops, 16)
                        if lo <= t < hi:
                            targets.add(t)
                elif memory_operand(addr, size, ops) in iat_slots:
                    if mn == "call":
                        api_calls += 1  # appel d'une fonction Windows via la table d'imports
                elif mn == "call":
                    calls_indirect += 1
                else:
                    jmp_indirect += 1
            elif mn in ("ret", "retf"):
                rets += 1
            elif mn in SPECIAL_INSTRUCTIONS:
                special[mn] += 1

    return {
        "instructions": n,
        "data_bytes_in_code": data_bytes,
        "x87": x87,
        "mmx": mmx,
        "sse": sse,
        "calls_direct": calls_direct,
        "api_calls": api_calls,
        "calls_indirect": calls_indirect,
        "jmp_indirect": jmp_indirect,
        "ret": rets,
        "direct_call_targets": len(targets),
        "special": dict(special),
        "seconds": round(time.time() - started, 1),
    }


def analyse(path: str, do_disasm: bool) -> dict:
    with open(path, "rb") as f:
        raw = f.read()
    if raw[:4] == b"\x7fELF":
        raise ValueError("c'est un fichier ELF (exécutable PS2, Linux…), pas un exe Windows. "
                         "Ce script analyse uniquement les exe Windows.")
    pe = pefile.PE(data=raw)

    fh, oh = pe.FILE_HEADER, pe.OPTIONAL_HEADER
    is64 = oh.Magic == 0x20B
    ep = oh.AddressOfEntryPoint
    ep_section = pe.get_section_by_rva(ep)
    has_relocs = hasattr(pe, "DIRECTORY_ENTRY_BASERELOC") and not (fh.Characteristics & 0x0001)

    stamp = dt.datetime.fromtimestamp(fh.TimeDateStamp, dt.timezone.utc)
    stamp_reliable = 1995 <= stamp.year <= dt.datetime.now(dt.timezone.utc).year

    sections = []
    for s in pe.sections:
        sections.append({
            "name": section_name(s),
            "rva": s.VirtualAddress,
            "virtual_size": s.Misc_VirtualSize,
            "raw_size": s.SizeOfRawData,
            "entropy": round(s.get_entropy(), 2),
            "flags": section_flags(s),
            "executable": is_exec(s),
        })

    # --- protection / compression ---
    hints = []
    for sec in sections:
        label = SECTION_SIGNATURES.get(sec["name"].lower())
        if label:
            hints.append(f"section « {sec['name']} » : signature {label}")
    lowered = raw.lower()
    for needle, label in STRING_SIGNATURES.items():
        if needle in lowered:
            hints.append(f"chaîne « {needle.decode('latin-1')} » trouvée : indice {label}")
    for sec in sections:
        if sec["executable"] and sec["entropy"] > 7.2:
            hints.append(f"section de code « {sec['name']} » très entropique ({sec['entropy']}) : "
                         f"code probablement compressé ou chiffré")
        if sec["executable"] and sec["raw_size"] == 0 and sec["virtual_size"] > 0:
            hints.append(f"section de code « {sec['name']} » vide sur disque mais {fmt(sec['virtual_size'])} octets "
                         f"en mémoire : remplie au lancement (typique d'une protection ou d'un compresseur)")
    if ep_section is None:
        hints.append("le point d'entrée est hors de toute section (très inhabituel)")
    elif ep_section.Characteristics & SCN_WRITE:
        hints.append(f"le point d'entrée est dans une section inscriptible (« {section_name(ep_section)} ») : "
                     f"typique d'un code qui se décompresse lui-même")

    imports, iat_slots = collect_imports(pe)
    total_imports = sum(len(v) for v in imports.values())
    all_funcs = {name for names in imports.values() for name in names}
    if total_imports < 30 and {"LoadLibraryA", "GetProcAddress"} & all_funcs:
        hints.append(f"seulement {total_imports} fonctions importées, dont LoadLibrary/GetProcAddress : "
                     f"les vraies importations sont sans doute cachées (exe protégé ou compressé)")

    by_category: dict[str, list[str]] = {}
    for dll in sorted(imports):
        by_category.setdefault(dll_category(dll), []).append(dll)

    key_functions = sorted({f"{name} ({KEY_FUNCTIONS[name]})" for name in all_funcs if name in KEY_FUNCTIONS})

    own_name = os.path.basename(path).lower()  # une DLL contient souvent son propre nom
    string_dlls = {m.decode("latin-1").lower() for m in DLL_STRING_RE.findall(raw)}
    dynamic_dlls = sorted(d for d in string_dlls
                          if d not in imports and d != own_name
                          and not d.startswith((".", "api-ms-win-", "ext-ms-")))

    overlay_start = pe.get_overlay_data_start_offset()
    tls_callbacks = False
    if hasattr(pe, "DIRECTORY_ENTRY_TLS"):
        tls_callbacks = bool(pe.DIRECTORY_ENTRY_TLS.struct.AddressOfCallBacks)

    report = {
        "file": {
            "path": os.path.abspath(path),
            "size": len(raw),
            "sha256": hashlib.sha256(raw).hexdigest(),
            "version_info": version_info(pe),
            "overlay_bytes": (len(raw) - overlay_start) if overlay_start else 0,
        },
        "header": {
            "machine": MACHINES.get(fh.Machine, hex(fh.Machine)),
            "format": "PE32+ (64 bits)" if is64 else "PE32 (32 bits)",
            "timestamp_utc": stamp.strftime("%Y-%m-%d %H:%M"),
            "timestamp_reliable": stamp_reliable,
            "linker": f"{oh.MajorLinkerVersion}.{oh.MinorLinkerVersion}",
            "linker_guess": LINKER_VERSIONS.get((oh.MajorLinkerVersion, oh.MinorLinkerVersion)),
            "rich_builds": rich_builds(pe),
            "subsystem": SUBSYSTEMS.get(oh.Subsystem, str(oh.Subsystem)),
            "image_base": oh.ImageBase,
            "image_size": oh.SizeOfImage,
            "entry_point_rva": ep,
            "entry_point_section": section_name(ep_section) if ep_section else None,
            "entry_loader_patch": None if is64 else entry_loader_patch(pe, ep),
            "relocations": has_relocs,
            "aslr": bool(oh.DllCharacteristics & 0x0040),
            "tls_callbacks": tls_callbacks,
        },
        "sections": sections,
        "protection_hints": hints,
        "imports": imports,
        "imports_by_category": by_category,
        "imports_total": total_imports,
        "key_functions": key_functions,
        "dll_names_in_strings_not_imported": dynamic_dlls,
        "code": None,
    }

    if do_disasm and capstone is not None:
        exec_sections = [s for s in pe.sections if is_exec(s) and s.SizeOfRawData]
        print(f"Désassemblage de {sum(s.SizeOfRawData for s in exec_sections) / 1e6:.1f} Mo de code…",
              file=sys.stderr, flush=True)
        report["code"] = analyse_code(pe, exec_sections, is64, iat_slots)

    report["verdict"] = verdict(report)
    return report


def verdict(r: dict) -> list[str]:
    out = []
    h = r["header"]
    cats = r["imports_by_category"]
    funcs = {name for names in r["imports"].values() for name in names}
    graphics = " ".join(cats.get("Graphismes", []) + r["dll_names_in_strings_not_imported"])

    if h["entry_loader_patch"]:
        out.append(f"Exe modifié : son point d'entrée charge « {h['entry_loader_patch']['dll']} » avant le jeu "
                   f"(chargeur de mods comme kitserver). Pour le port, partir de l'exe d'origine non modifié.")

    if h["format"].startswith("PE32+"):
        out.append("Exe 64 bits : ce n'est pas le PES5.exe d'origine (le jeu PC de 2005 est en 32 bits). "
                   "Vérifie que c'est le bon fichier.")

    if "d3d9" in graphics:
        out.append("Rendu Direct3D 9 : il faudra une couche de traduction Direct3D 9 vers vitaGL. "
                   "C'est probablement le plus gros chantier du port.")
    elif "d3d8" in graphics:
        out.append("Rendu Direct3D 8 : il faudra une couche de traduction Direct3D 8 vers vitaGL "
                   "(Halo CE Vita a traité le même problème pour Direct3D 8).")
    elif "opengl32" in graphics:
        out.append("Rendu OpenGL : gros avantage, vitaGL implémente une large partie d'OpenGL.")
    elif "ddraw" in graphics:
        out.append("Rendu DirectDraw : de la 2D, plus simple à porter.")
    else:
        out.append("Aucune bibliothèque 3D visible (ni Direct3D, ni OpenGL) : soit le programme n'en utilise pas, "
                   "soit il la charge dynamiquement, soit une protection cache ses imports.")

    if r["protection_hints"]:
        out.append("Indices de protection ou de compression (détail plus haut). La recompilation statique "
                   "a besoin d'un exe dont le code est lisible tel quel ; un code chiffré ne se recompile pas. "
                   "Contourner une protection pose une question juridique : voir docs/PES5.md.")
    else:
        out.append("Aucun indice de protection connu. Ce n'est pas une garantie, mais c'est bon signe.")

    if {"GetDriveTypeA", "GetVolumeInformationA"} & funcs:
        out.append("Le programme interroge les lecteurs de disque (GetDriveType / GetVolumeInformation). "
                   "La Vita n'a pas de lecteur : la couche Win32 du port devra répondre à ces appels.")

    if not h["relocations"]:
        out.append(f"Pas de relocations : le code suppose d'être chargé à l'adresse 0x{h['image_base']:X}. "
                   f"Comme dans repentogxm, il faudra placer le code et les données à cette adresse fixe "
                   f"(kubridge) ou traduire toutes les adresses.")

    code = r["code"]
    if code and code["instructions"]:
        n = code["instructions"]
        out.append(f"Volume : environ {fmt(n)} instructions x86 et environ {fmt(code['direct_call_targets'])} "
                   f"fonctions appelées directement. C'est l'ordre de grandeur du code à recompiler.")
        if code["x87"] / n > 0.02:
            out.append(f"x87 : {100 * code['x87'] / n:.1f} % des instructions. Le recompilateur doit gérer la pile "
                       f"flottante x87 ; sa précision de 80 bits devient du 64 bits sur la Vita.")
        if code["sse"] or code["mmx"]:
            out.append(f"SIMD : {fmt(code['sse'])} instructions SSE et {fmt(code['mmx'])} instructions MMX, "
                       f"à traduire vers NEON ou VFP (attention : NEON ne fait que de la simple précision).")
        if code["calls_indirect"] or code["jmp_indirect"]:
            out.append(f"Branchements indirects : {fmt(code['calls_indirect'])} appels et "
                       f"{fmt(code['jmp_indirect'])} sauts (fonctions virtuelles C++, pointeurs de fonction, "
                       f"tables de switch). Le recompilateur aura besoin d'une table « adresse x86 vers fonction C ».")
        if code["special"]:
            out.append("Instructions à remplacer : " + ", ".join(
                f"{k} x{v} ({SPECIAL_INSTRUCTIONS[k]})" for k, v in sorted(code["special"].items())) + ".")

    win32 = sum(len(r["imports"][d]) for cat in ("Système Windows", "Runtime C/C++") for d in cats.get(cat, []))
    out.append(f"Compatibilité Windows : {fmt(win32)} fonctions système ou du runtime C importées, à réimplémenter "
               f"ou à remplacer par des bouchons dans une couche Win32 minimale.")

    third = cats.get(THIRD_PARTY, [])
    if third:
        out.append("Bibliothèques tierces à remplacer ou porter : " + ", ".join(third) + ".")
    if h["tls_callbacks"]:
        out.append("Callbacks TLS présents : du code s'exécute avant le point d'entrée (parfois une protection).")
    return out


# ---------------------------------------------------------------------------
# Affichage
# ---------------------------------------------------------------------------

def title(text: str) -> None:
    print(f"\n== {text} " + "=" * max(0, 70 - len(text)))


def kv(label: str, value: str) -> None:
    print(f"{label:<17}: {value}")


def print_report(r: dict, all_imports: bool) -> None:
    f, h = r["file"], r["header"]
    title("Fichier")
    kv("Chemin", f["path"])
    kv("Taille", f"{fmt(f['size'])} octets")
    kv("SHA-256", f["sha256"])
    for key, label in VERSION_KEYS:
        if key in f["version_info"]:
            kv(label, f["version_info"][key])
    if f["overlay_bytes"]:
        kv("Overlay", f"{fmt(f['overlay_bytes'])} octets de données ajoutées après l'image PE")

    title("En-tête")
    kv("Machine", f"{h['machine']}, {h['format']}")
    note = "date déclarée dans l'exe" if h["timestamp_reliable"] else \
        "valeur non fiable : sans doute une empreinte de build, pas une date"
    kv("Compilé le", f"{h['timestamp_utc']} UTC ({note})")
    kv("Éditeur de liens", h["linker"] + (f" -> {h['linker_guess']}" if h["linker_guess"] else ""))
    if h["rich_builds"]:
        kv("Builds MSVC", ", ".join(map(str, h["rich_builds"])) + " (en-tête Rich)")
    kv("Type", h["subsystem"])
    kv("ImageBase", f"0x{h['image_base']:08X} (taille en mémoire {fmt(h['image_size'])} octets)")
    kv("Point d'entrée", f"RVA 0x{h['entry_point_rva']:X}, section {h['entry_point_section']}")
    if h["entry_loader_patch"]:
        p = h["entry_loader_patch"]
        kv("  détourné", f"charge « {p['dll']} » puis saute au vrai point d'entrée 0x{p['real_entry_va']:X}")
    kv("Relocations", "oui" if h["relocations"] else "non (adresse de chargement fixe)")
    kv("ASLR", "oui" if h["aslr"] else "non")
    kv("Callbacks TLS", "oui" if h["tls_callbacks"] else "non")

    title("Sections")
    print(f"{'Nom':<10} {'RVA':>10} {'Taille mém.':>13} {'Taille disque':>14} {'Entropie':>9}  Droits")
    for s in r["sections"]:
        print(f"{s['name']:<10} 0x{s['rva']:08X} {fmt(s['virtual_size']):>13} {fmt(s['raw_size']):>14} "
              f"{s['entropy']:>9}  {s['flags']}")

    title("Protection / compression")
    if r["protection_hints"]:
        for hint in r["protection_hints"]:
            print(f"- {hint}")
    else:
        print("Aucun indice connu trouvé.")

    title(f"Imports ({fmt(r['imports_total'])} fonctions, {len(r['imports'])} DLL)")
    for cat, dlls in r["imports_by_category"].items():
        print(f"{cat} :")
        for dll in dlls:
            names = r["imports"][dll]
            shown = names if all_imports else names[:8]
            more = "" if all_imports or len(names) <= 8 else ", …"
            print(f"  {dll} ({len(names)}) : {', '.join(shown)}{more}")
    if r["key_functions"]:
        print("Fonctions notables :")
        for kf in r["key_functions"]:
            print(f"  - {kf}")
    if r["dll_names_in_strings_not_imported"]:
        print("DLL citées dans l'exe mais pas importées (chargement dynamique probable) :")
        print("  " + ", ".join(r["dll_names_in_strings_not_imported"]))

    c = r["code"]
    if c:
        title(f"Code x86 (désassemblage linéaire, {c['seconds']} s)")
        n = max(c["instructions"], 1)
        print(f"Instructions          : {fmt(c['instructions'])} "
              f"(+ {fmt(c['data_bytes_in_code'])} octets de données mêlées au code)")
        print(f"x87 (flottants FPU)   : {fmt(c['x87'])} ({100 * c['x87'] / n:.1f} %)")
        print(f"SSE / MMX             : {fmt(c['sse'])} / {fmt(c['mmx'])}")
        print(f"Appels directs        : {fmt(c['calls_direct'])}, vers environ "
              f"{fmt(c['direct_call_targets'])} fonctions distinctes")
        print(f"Appels d'API Windows  : {fmt(c['api_calls'])} (via la table d'imports)")
        print(f"Appels indirects      : {fmt(c['calls_indirect'])}   Sauts indirects : {fmt(c['jmp_indirect'])}"
              f"   ret : {fmt(c['ret'])}")
        if c["special"]:
            print("Instructions spéciales: " + ", ".join(f"{k} x{v}" for k, v in sorted(c["special"].items())))
        print("(Estimations : le désassemblage linéaire peut prendre des données pour du code.)")

    title("Ce que ça implique pour un port Vita")
    for line in r["verdict"]:
        print(f"- {line}")


def main() -> int:
    for stream in (sys.stdout, sys.stderr):
        if stream.encoding and stream.encoding.lower() not in ("utf-8", "utf8"):
            stream.reconfigure(encoding="utf-8", errors="replace")

    ap = argparse.ArgumentParser(description="Analyse un exe Windows en vue d'un port PS Vita par recompilation statique.")
    ap.add_argument("exe", help="chemin de l'exécutable (ex. PES5.exe)")
    ap.add_argument("--json", metavar="FICHIER", help="écrit aussi le rapport complet en JSON")
    ap.add_argument("--no-disasm", action="store_true", help="saute l'analyse du code (plus rapide)")
    ap.add_argument("--all-imports", action="store_true", help="affiche toutes les fonctions importées")
    args = ap.parse_args()

    if not os.path.isfile(args.exe):
        print(f"Fichier introuvable : {args.exe}", file=sys.stderr)
        return 1
    if not args.no_disasm and capstone is None:
        print("capstone absent : l'analyse du code est sautée.", file=sys.stderr)

    try:
        report = analyse(args.exe, do_disasm=not args.no_disasm)
    except (pefile.PEFormatError, ValueError) as e:
        print(f"Ce fichier n'est pas un exe Windows exploitable : {e}", file=sys.stderr)
        return 2

    print_report(report, args.all_imports)

    if args.json:
        with open(args.json, "w", encoding="utf-8") as out:
            json.dump(report, out, ensure_ascii=False, indent=2)
        print(f"\nRapport JSON écrit dans {os.path.abspath(args.json)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
