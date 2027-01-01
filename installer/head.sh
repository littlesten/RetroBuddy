#!/bin/bash
# RetroBuddy installer for Steam Deck. Double-click it and choose Execute, or run it from a terminal.
# It unpacks itself, then shows Install, or Update / Reinstall / Uninstall if RetroBuddy is already here.
S="$(readlink -f "$0")"; C="${XDG_CACHE_HOME:-$HOME/.cache}"; mkdir -p "$C"
fail() { echo "$1" >&2; if command -v kdialog >/dev/null; then kdialog --title "RetroBuddy Setup" --error "$1"; elif command -v zenity >/dev/null; then zenity --error --title="RetroBuddy Setup" --text="$1"; fi; exit 1; }
T="$(mktemp -d "$C/retrobuddy-setup.XXXXXX")" || fail "There's no room to unpack the installer. Free some space and try again."
trap 'rm -rf "$T"' EXIT
L="$(awk '/^__PAYLOAD__$/ { print NR + 1; exit }' "$S")"
tail -n +"$L" "$S" | tar xz -C "$T" 2>/dev/null || fail "The installer is damaged or there's no room to unpack it. Download it again and try once more."
"$T/RetroBuddy/retrobuddy" --setup || fail "The installer couldn't open its window. Run it in Desktop Mode."
exit 0
__PAYLOAD__
