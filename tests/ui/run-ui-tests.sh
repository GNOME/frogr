#!/bin/bash
#
# run-ui-tests.sh -- Run frogr's UI tests in an isolated, headless session
#
# Copyright (C) 2026 Mario Sanchez Prada
#
# This program is free software; you can redistribute it and/or
# modify it under the terms of version 3 of the GNU General Public
# License as published by the Free Software Foundation.
#
# Usage: run-ui-tests.sh <path-to-installed-frogr>
#
# frogr must have been built with -Denable-test-hooks=true and installed
# (it loads its UI files from the installation prefix). The tests run on
# a private Xvfb display, D-Bus session and accessibility bus, with
# throwaway XDG directories, a mock Flickr server and a fake web browser,
# so they never touch the user's session, configuration or Flickr account.
#
# Environment variables:
#   FROGR_TEST_WORKDIR   Directory for logs, screenshots and generated
#                        files (default: a new temporary directory).
#   FROGR_TEST_WRAPPER   Command to run frogr under (e.g. "valgrind").
#   FROGR_TEST_WAYLAND   Run a reduced set of tests in a headless Wayland
#                        compositor (mutter) instead of in Xvfb.
#
# See README.md for more details.

set -e

if [ $# -lt 1 ]; then
    echo "Usage: $0 <path-to-installed-frogr>" >&2
    exit 2
fi

FROGR_BIN=$(realpath "$1")
shift
TESTS_DIR=$(dirname "$(realpath "$0")")

# Never talk to the real Flickr from the tests
if ! grep -q FROGR_FLICKR_BASE_URL "$FROGR_BIN"; then
    echo "$FROGR_BIN was not built with -Denable-test-hooks=true" >&2
    exit 2
fi

if [ -z "$FROGR_TEST_WORKDIR" ]; then
    FROGR_TEST_WORKDIR=$(mktemp -d -t frogr-ui-tests.XXXXXX)
fi
mkdir -p "$FROGR_TEST_WORKDIR"
export FROGR_TEST_WORKDIR=$(realpath "$FROGR_TEST_WORKDIR")

# Not already inside our own private session: re-run under one. The
# session bus can't activate any service, so that nothing from the host
# (portals, systemd units...) gets involved in the tests.
if [ -z "$FROGR_TEST_IN_SESSION" ]; then
    export FROGR_TEST_IN_SESSION=1
    cat > "$FROGR_TEST_WORKDIR/session-bus.conf" <<EOF
<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN"
 "http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">
<busconfig>
  <type>session</type>
  <listen>unix:tmpdir=/tmp</listen>
  <auth>EXTERNAL</auth>
  <policy context="default">
    <allow send_destination="*" eavesdrop="true"/>
    <allow eavesdrop="true"/>
    <allow own="*"/>
  </policy>
</busconfig>
EOF
    exec dbus-run-session --config-file="$FROGR_TEST_WORKDIR/session-bus.conf" -- \
         "$0" "$FROGR_BIN" "$@"
fi

W=$FROGR_TEST_WORKDIR
PIDS=()
PRIVATE_RUNTIME_DIR=
cleanup () {
    for pid in "${PIDS[@]}"; do
        kill "$pid" 2>/dev/null || true
    done
    # Only ever remove the runtime directory created here, never the
    # one inherited from the session
    if [ -n "$PRIVATE_RUNTIME_DIR" ]; then
        rm -rf "$PRIVATE_RUNTIME_DIR"
    fi
}
trap cleanup EXIT

# Isolated home directories
export HOME=$W/home
export XDG_CONFIG_HOME=$HOME/.config
export XDG_DATA_HOME=$HOME/.local/share
export XDG_CACHE_HOME=$HOME/.cache
mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME/applications" "$XDG_CACHE_HOME"

# Sockets go there, so keep its path short (they can't be too long)
PRIVATE_RUNTIME_DIR=$(mktemp -d -t frogr-ui-tests-runtime.XXXXXX)
export XDG_RUNTIME_DIR=$PRIVATE_RUNTIME_DIR

# Predictable behaviour: untranslated strings, no portals, no GSettings
# from the user's session, abort on any GLib critical warning.
export LC_ALL=C.UTF-8 LANG=C.UTF-8 LANGUAGE=
export GTK_USE_PORTAL=0 GDK_DEBUG=no-portals
# No GPU is expected here: avoid warnings from GTK 4 trying to use Vulkan
export GDK_DISABLE=vulkan
export GSETTINGS_BACKEND=memory
export G_DEBUG=fatal-criticals
export NO_AT_BRIDGE=0 GTK_A11Y=atspi
export GTK_THEME=Adwaita

# Fake web browser, image viewer and help browser: they just log the
# URIs they were asked to open, so the tests can check them.
cat > "$XDG_DATA_HOME/applications/frogr-test-opener.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Frogr Test Opener
Exec=sh -c 'for uri in "\$@"; do echo "\$uri" >> "$W/opened-uris.log"; done' sh %U
MimeType=x-scheme-handler/http;x-scheme-handler/https;x-scheme-handler/help;image/jpeg;image/jpg;image/png;video/mpeg;video/ogg;
NoDisplay=true
EOF
cat > "$XDG_CONFIG_HOME/mimeapps.list" <<EOF
[Default Applications]
x-scheme-handler/http=frogr-test-opener.desktop
x-scheme-handler/https=frogr-test-opener.desktop
x-scheme-handler/help=frogr-test-opener.desktop
image/jpeg=frogr-test-opener.desktop
image/jpg=frogr-test-opener.desktop
image/png=frogr-test-opener.desktop
video/mpeg=frogr-test-opener.desktop
video/ogg=frogr-test-opener.desktop
EOF
: > "$W/opened-uris.log"

if [ -n "$FROGR_TEST_WAYLAND" ]; then
    # Headless Wayland compositor: there is no way to synthesize input
    # here, so only a reduced set of tests using AT-SPI actions is run
    WAYLAND_DISPLAY=frogr-test-$$
    mutter --headless --wayland --no-x11 --virtual-monitor 1280x960 \
           --wayland-display "$WAYLAND_DISPLAY" > "$W/mutter.log" 2>&1 &
    PIDS+=($!)
    export WAYLAND_DISPLAY GDK_BACKEND=wayland
    unset DISPLAY
    for i in $(seq 50); do
        [ -S "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" ] && break
        sleep 0.1
    done
else
    # Virtual X display (input is synthesized through XTest)
    DISPLAY_NUM=$((100 + $$ % 400))
    Xvfb ":$DISPLAY_NUM" -screen 0 1280x960x24 -nolisten tcp > "$W/xvfb.log" 2>&1 &
    PIDS+=($!)
    export DISPLAY=":$DISPLAY_NUM" GDK_BACKEND=x11
    unset WAYLAND_DISPLAY
    for i in $(seq 50); do
        [ -e "/tmp/.X11-unix/X$DISPLAY_NUM" ] && break
        sleep 0.1
    done
fi

# Private accessibility bus, run directly with dbus-daemon so that
# activating the AT-SPI registry does not depend on systemd.
export AT_SPI_BUS_ADDRESS="unix:path=$XDG_RUNTIME_DIR/at-spi-bus"
dbus-daemon --config-file=/usr/share/defaults/at-spi2/accessibility.conf \
            --address="$AT_SPI_BUS_ADDRESS" --nofork > "$W/a11y-bus.log" 2>&1 &
PIDS+=($!)
sleep 0.5
/usr/libexec/at-spi2-registryd --use-gnome-session=0 > "$W/registryd.log" 2>&1 &
PIDS+=($!)

# Mock Flickr server
: > "$W/flickr-requests.log"
rm -f "$W/flickr-port"
python3 -I "$TESTS_DIR/mock-flickr.py" "$W/flickr-port" "$W/flickr-requests.log" \
        > "$W/mock-flickr.log" 2>&1 &
PIDS+=($!)
for i in $(seq 50); do
    [ -s "$W/flickr-port" ] && break
    sleep 0.1
done
export FROGR_FLICKR_BASE_URL="http://127.0.0.1:$(cat "$W/flickr-port")/services"

python3 -I "$TESTS_DIR/frogr-ui-tests.py" "$FROGR_BIN" "$@"
