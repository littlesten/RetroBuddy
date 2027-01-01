#!/bin/bash
# tests/run.sh <folder with game-boy-test-roms v7.0>
cd "$(dirname "$0")/.."; R=$1; T=/tmp/coretest; g++ -O2 -std=c++17 tests/coretest.cpp src/gb.cpp -o $T || exit 1
for r in $R/blargg/{cpu_instrs/cpu_instrs,instr_timing/instr_timing,mem_timing/mem_timing,mem_timing-2/mem_timing,dmg_sound/dmg_sound,cgb_sound/cgb_sound}.gb $R/blargg/dmg_sound/rom_singles/*.gb; do [ -f "$r" ] && echo "$(timeout 60 $T "$r" serial 4000) $(basename "$r")"; done
for a in "dmg-acid2/dmg-acid2.gb dmg-acid2/dmg-acid2-dmg.png" "cgb-acid2/cgb-acid2.gbc cgb-acid2/cgb-acid2.png"; do set -- $a; $T $R/$1 shot /tmp/a.ppm 60; echo "$1 differing pixels: $(compare -metric AE /tmp/a.ppm $R/$2 null: 2>&1)"; done
p=0; n=0; while read -r r; do n=$((n+1)); o=$(timeout 20 $T "$r" mooneye 1200); [ "$o" = PASS ] && p=$((p+1)) || echo "  $o ${r#$R/}"; done < <(find $R/mooneye-test-suite/{acceptance,emulator-only} -name '*.gb' | grep -vE -- '-(S|sgb|sgb2|mgb|dmg0|A)\.gb|boot_|multicart' | sort); echo "mooneye $p/$n"
