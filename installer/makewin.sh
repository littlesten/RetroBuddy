#!/bin/bash
# installer/makewin.sh <folder holding RetroBuddy/> <output.exe>
set -e; H="$(cd "$(dirname "$0")" && pwd)"; O="$(realpath -m "$2")"; W=$(mktemp -d); (cd "$H" && python3 -m ziglang rc setup.rc $W/setup.res)
python3 -m ziglang cc -target x86_64-windows-gnu -O2 -I$H/../third_party/miniz -c $H/../third_party/miniz/miniz.c -o $W/miniz.o
python3 -m ziglang c++ -target x86_64-windows-gnu -std=c++17 -O2 -s -municode -I$H/../third_party/miniz $H/setup.cpp $W/miniz.o $W/setup.res -Wl,--subsystem,windows -o $W/setup.exe
(cd "$1" && zip -qr $W/p.zip RetroBuddy); python3 - "$W" "$O" <<'P'
import struct,sys; w,o=sys.argv[1:]; z=open(w+'/p.zip','rb').read(); open(o,'wb').write(open(w+'/setup.exe','rb').read()+z+b'RBSETUP1'+struct.pack('<Q',len(z)))
P
rm -rf $W
