# Environnement de développement PS Vita (VitaSDK + vitaGL) pour Git Bash.
# Utilisation, dans chaque nouveau terminal Git Bash :
#   source /c/Gxming/PS2VITA/env.sh

# Racine du projet : le dossier de ce fichier (le projet peut être placé n'importe où).
PS2VITA_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# Chemin au format C:/... : il est compris à la fois par les outils natifs Windows
# (cmake.exe, arm-vita-eabi-gcc.exe) et par les outils MSYS (make, cp, sh).
export VITASDK="$(cygpath -m "$PS2VITA_ROOT/vitasdk")"

# Ordre : outils VitaSDK, puis make (tools/bin), puis cmake + ninja (tools/venv).
export PATH="$PS2VITA_ROOT/vitasdk/bin:$PS2VITA_ROOT/tools/bin:$PS2VITA_ROOT/tools/venv/Scripts:$PATH"

# Analyse d'un exe Windows en vue d'un port (lecture seule) : inspect_pe /c/chemin/PES5.exe [--json f.json]
inspect_pe() { "$PS2VITA_ROOT/tools/venv/Scripts/python.exe" -I "$PS2VITA_ROOT/tools/scripts/inspect_pe.py" "$@"; }

echo "VitaSDK : $VITASDK"
command -v arm-vita-eabi-gcc >/dev/null && arm-vita-eabi-gcc --version | head -1
