cd /home/claude/next; export ZT=x86_64-linux-gnu.2.28
nice ninja -C b-ml -k 0 > ml.log 2>&1; echo done >> ml.log; nice ninja -C b-mw -k 0 > mw.log 2>&1; echo done >> mw.log
