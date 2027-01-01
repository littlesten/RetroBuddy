cd /home/claude/next; ZT=x86_64-linux-gnu.2.28 ninja -k 0 -j2 -C b-pl > pl.log 2>&1; echo "end $?" >> pl.log; ninja -k 0 -j2 -C b-pw > pw.log 2>&1; echo "end $?" >> pw.log
