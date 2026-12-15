#!/usr/bin/env bash
# install_autostart.sh - start a pk program when the Pi's desktop logs in.
#
#   install_autostart.sh <name> <program> [arguments...]
#   install_autostart.sh cube-cup ~/projects/cpp_cube_cup/build/cube_cup
#
# Writes ~/.config/autostart/<name>.desktop (Raspberry Pi OS runs these under labwc, Wayfire and
# X11), using kiosk_run.sh, and turns screen blanking off. pi-display can switch between this and
# the other kiosks by moving that file. Undo: rm ~/.config/autostart/<name>.desktop
set -eu
if [ $# -lt 2 ]; then sed -n '2,10p' "$0"; exit 1; fi
NAME="$1"; BIN="$(readlink -f "$2")"; shift 2
HERE="$(cd "$(dirname "$0")" && pwd)"
chmod +x "$HERE/kiosk_run.sh"
mkdir -p "$HOME/.config/autostart"
cat > "$HOME/.config/autostart/$NAME.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=$NAME
Exec=$HERE/kiosk_run.sh $BIN $*
X-GNOME-Autostart-enabled=true
EOF
if command -v raspi-config >/dev/null; then sudo raspi-config nonint do_blanking 1 || true; fi
echo "Installed: $NAME starts at login ($HOME/.config/autostart/$NAME.desktop)."
echo "The Pi should boot to the desktop with auto-login (raspi-config -> System Options -> Boot / Auto Login)."
