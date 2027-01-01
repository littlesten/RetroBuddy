#!/bin/bash
# installer/make.sh <folder holding RetroBuddy/> <output.sh>
set -e; { cat "$(dirname "$0")/head.sh"; tar cz -C "$1" --owner=0 --group=0 RetroBuddy; } > "$2"; chmod +x "$2"
