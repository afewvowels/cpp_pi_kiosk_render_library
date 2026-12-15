#!/usr/bin/env bash
# kiosk_run.sh - start a pk program full screen on the Pi's own screen, also from SSH.
#
#   kiosk_run.sh ~/projects/cpp_cube_cup/build/cube_cup [--STATS=1 ...]
#
# Closes a copy of the same program that's already running, finds the desktop session's screen
# (Wayland or X11) when started over SSH, and runs the program from its own folder so it finds
# its settings file and assets.
set -u
BIN="$(readlink -f "$1")"; shift || true
if [ ! -x "$BIN" ]; then echo "Not a program: $BIN" >&2; exit 1; fi
NAME="$(basename "$BIN")"

if pkill -x "$NAME" 2>/dev/null; then
  for i in $(seq 1 30); do pgrep -x "$NAME" >/dev/null || break; sleep 0.1; done
fi

export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/run/user/$(id -u)}"
if [ -z "${WAYLAND_DISPLAY:-}" ] && [ -S "$XDG_RUNTIME_DIR/wayland-0" ]; then export WAYLAND_DISPLAY=wayland-0; fi
export DISPLAY="${DISPLAY:-:0}"
# With no desktop running at all, SDL can draw straight to the screen (KMS/DRM)
if [ ! -S "$XDG_RUNTIME_DIR/${WAYLAND_DISPLAY:-none}" ] && [ ! -S /tmp/.X11-unix/X0 ]; then
  export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-kmsdrm}"
fi

cd "$(dirname "$BIN")"
exec "$BIN" "$@"
