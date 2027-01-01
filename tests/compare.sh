#!/bin/bash
# tests/compare.sh gba|md REFERENCE.so FRAMES EVERY game... : how closely each picture matches a reference emulator
M=$1; REF=$2; N=$3; EV=$4; shift 4; T=/tmp/cmp; rm -rf $T; mkdir -p $T
for g in "$@"; do b=$(basename "${g%.*}"); (timeout 60 /tmp/ht $M "$g" $N $T/a_$b $EV >/dev/null 2>&1 || echo "  ours stopped: $b") & (timeout 60 /tmp/ht $REF "$g" $N $T/b_$b $EV >/dev/null 2>&1) & wait; done
python3 - $T $N $EV "$@" <<'P'
import sys,os,numpy as np
from PIL import Image
T,N,E=sys.argv[1],int(sys.argv[2]),int(sys.argv[3])
for g in sys.argv[4:]:
    b=os.path.basename(os.path.splitext(g)[0]);r=[]
    for f in range(E,N+1,E):
        try:
            x=np.array(Image.open(f'{T}/a_{b}_{f:05d}.ppm')).astype(int);y=np.array(Image.open(f'{T}/b_{b}_{f:05d}.ppm')).astype(int)
            r.append('size' if x.shape!=y.shape else round(100*float((abs(x-y).max(2)<=(24 if os.environ.get("MDPAD") else 16)).mean())))
        except Exception as e: r.append('-')
    a=[np.fromfile(f'{T}/{k}_{b}.pcm',dtype='<i2').astype(float) if os.path.exists(f'{T}/{k}_{b}.pcm') else np.zeros(2) for k in 'ab']; print(f"{b[:26]:26}",r,'loud',*[int(np.sqrt((q*q).mean())) if len(q) else 0 for q in a])
P
