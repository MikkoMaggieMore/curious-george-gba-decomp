#!/usr/bin/env bash
# Recover and name the game's C++ classes. Run after tools/ghidra/run_analysis.sh.
#   ./tools/classes/run.sh /path/to/ghidra_11.x_PUBLIC
# Steps: find vtables -> factory table -> RTTI (type IDs, GetClassName, Cast) ->
# constructors -> class table -> Ghidra names -> re-export -> C++ header + docs.
set -euo pipefail
GHIDRA=${1:?path to Ghidra install}
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
T=$ROOT/tools/classes; H=$GHIDRA/support/analyzeHeadless; S=$ROOT/tools/ghidra
W=$ROOT/build/classes; mkdir -p "$W/romwork"
ln -sf "$ROOT/baserom/curiousgeorge.gba" "$W/romwork/cg.gba"
ln -sfn "$ROOT/decomp/ghidra" "$W/out2"
cd "$W"
py() { python3 -I "$T/$1" "${@:2}"; }
py find_vtables.py romwork/cg.gba vt.json
py link.py
py classes.py
py gen_missing.py
# make functions of table-only targets (vtable methods, create functions, state handlers)
"$H" "$ROOT/ghidra_project" cg -process -noanalysis -scriptPath "$S" -postScript GbaTables.java "$W/missing.txt"
"$H" "$ROOT/ghidra_project" cg -process -noanalysis -scriptPath "$S" -postScript GbaExport.java "$ROOT/decomp/ghidra"
py link.py
py rodata_blocks.py romwork/cg.gba blocks.json
py rtti.py romwork/cg.gba rtti.json
py name_vtables.py out2/src
py final_classes.py
py tree.py
py gen_names.py
"$H" "$ROOT/ghidra_project" cg -process -noanalysis -scriptPath "$S" -postScript GbaNames.java "$W/names.tsv"
"$H" "$ROOT/ghidra_project" cg -process -noanalysis -scriptPath "$S" -postScript GbaExport.java "$ROOT/decomp/ghidra"
py gen_cpp.py "$ROOT/include/game/classes.hpp" "$ROOT/docs/classes.md"
cp final_classes.json class_layout.json names.tsv "$ROOT/decomp/classes/"
