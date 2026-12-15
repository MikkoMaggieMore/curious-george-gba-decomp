#!/usr/bin/env bash
# Reproduce the Ghidra analysis: ./tools/ghidra/run_analysis.sh /path/to/ghidra_11.x_PUBLIC
set -euo pipefail
GHIDRA=${1:?path to Ghidra install}
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
ROM=$ROOT/baserom/curiousgeorge.gba
PROJ=$ROOT/ghidra_project
H=$GHIDRA/support/analyzeHeadless
S=$ROOT/tools/ghidra
mkdir -p "$PROJ"
# 1. import raw ROM at 0x08000000 as ARMv4T (ARM7TDMI), add GBA memory map + IO labels
"$H" "$PROJ" cg -import "$ROM" -overwrite -loader BinaryLoader -loader-baseAddr 0x08000000 \
  -processor ARM:LE:32:v4t -cspec default -scriptPath "$S" -preScript GbaSetup.java
# 2. seed Thumb/ARM functions auto-analysis missed (push {..,lr} prologues in the code region)
"$H" "$PROJ" cg -process -scriptPath "$S" -postScript GbaSeed.java
# 3. export pseudo-C, function index, strings, crt0 disassembly
"$H" "$PROJ" cg -process -noanalysis -scriptPath "$S" -postScript GbaExport.java "$ROOT/decomp/ghidra"

# ---- Steps for the readable C++ (docs/cpp_conversion.md). They need the class
# tables from tools/classes/run.sh (decomp/classes/*.json, names.tsv).
P="python3 -I"
D=$ROOT/decomp
W=$ROOT/build/analysis; mkdir -p "$W"
# 4. name classes, methods and vtables
"$H" "$PROJ" cg -process -noanalysis -scriptPath "$S" -postScript GbaNames.java "$D/classes/names.tsv"
# 5. repair old-GCC control flow: BL used as a far branch, `mov pc` switch tables
$P "$ROOT/tools/classes/flowfix.py" "$ROM" "$W/flowfix.json"
"$H" "$PROJ" cg -process -noanalysis -scriptPath "$S" -postScript GbaRepair.java "$W/flowfix.json"
# 6. class field layouts from `this` accesses, then class structs, `this` typing and signatures
"$H" "$PROJ" cg -process -noanalysis -scriptPath "$S" -postScript GbaExport.java "$W/export_named"
$P "$ROOT/tools/classes/fields.py" "$D/classes/final_classes.json" "$W/export_named/src" "$W/fields.json"
"$H" "$PROJ" cg -process -noanalysis -scriptPath "$S" -postScript GbaTypes.java "$W/fields.json"
"$H" "$PROJ" cg -process -noanalysis -scriptPath "$S" -postScript GbaRomReadOnly.java
# 6b. drop code Ghidra found inside .rodata/assets and the fragments only it "called",
#     then add the register parameters still reported as in_r0..in_r3
$P "$ROOT/tools/classes/protect.py" "$ROM" "$W/protect.txt"
"$H" "$PROJ" cg -process -noanalysis -scriptPath "$S" -postScript GbaCleanData.java "$W/protect.txt"
"$H" "$PROJ" cg -process -noanalysis -scriptPath "$S" -postScript GbaParams.java
# 7. final export and conversion to C++
"$H" "$PROJ" cg -process -noanalysis -scriptPath "$S" -postScript GbaExport.java "$D/ghidra"
$P "$ROOT/tools/cpp/gen_layouts.py" "$W/fields.json" "$D/classes/final_classes.json" "$ROOT/include/game/class_layouts.hpp"
$P "$ROOT/tools/cpp/to_cpp.py" "$D/ghidra/src" "$D/classes/final_classes.json" "$W/fields.json" "$ROOT/src/decomp"
