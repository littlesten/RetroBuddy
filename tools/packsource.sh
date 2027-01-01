#!/bin/bash
# tools/packsource.sh: puts the source of RetroBuddy and of the cores it ships into dist/RetroBuddy-Source.zip
cd "$(dirname "$0")/.."; D=$(mktemp -d); mkdir $D/RetroBuddy-Source; cp -r README.md LICENSE.txt build.sh src browser tests installer tools steamart third_party coresrc coredata $D/RetroBuddy-Source; rm -f dist/RetroBuddy-Source.zip; O="$PWD/dist/RetroBuddy-Source.zip"; (cd $D && zip -qr "$O" RetroBuddy-Source); rm -rf $D
