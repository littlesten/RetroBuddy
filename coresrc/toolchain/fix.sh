# sourced by the compiler wrappers: the linker here has no --push-state
A=(); while [ $# -gt 0 ]; do case "$1" in -Xlinker) case "$2" in --push-state) ;; --pop-state) A+=(-Wl,--no-whole-archive);; *) A+=("-Wl,$2");; esac; shift 2;; -llib*-NOTFOUND) shift;; *) A+=("$1"); shift;; esac; done
