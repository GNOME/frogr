# frogr UI tests

Headless tests that run frogr and drive its user interface through the
accessibility layer (AT-SPI), the same way a user would: authorizing an
account, loading pictures, editing their details, adding them to sets and
groups, saving and opening projects, uploading, changing preferences...

Nothing ever reaches Flickr: requests go to a small mock server
(`mock-flickr.py`), which records them so the tests can check what frogr
sent. Everything runs on a private X server, D-Bus session and
accessibility bus, with throwaway home directories, so the tests don't
interfere with your session or your frogr configuration.

## Requirements

Xvfb, xdotool, ImageMagick, GStreamer (`gst-launch-1.0`, with the Theora
and Ogg plugins from "base", and `gdkpixbufsink` from "good"), dbus-daemon,
at-spi2-core and Python 3 with PyGObject (and mutter, for the Wayland
tests). On Fedora:

    dnf install xorg-x11-server-Xvfb xdotool ImageMagick dbus-daemon \
                python3-gobject at-spi2-core gstreamer1-plugins-base-tools \
                gstreamer1-plugins-base gstreamer1-plugins-good mutter

## Running

frogr must be built with test hooks, and installed (with either version of
GTK, set with `-Dgtk`):

    meson setup --prefix=/tmp/frogr -Denable-test-hooks=true _build
    ninja -C _build install
    tests/ui/run-ui-tests.sh /tmp/frogr/bin/frogr

In unprivileged containers (e.g. in CI), image loaders can't run in their
sandbox, so pictures can't be loaded. `ci-bwrap-shim.py` can be installed as
`bwrap` there to run them without it (see `.gitlab-ci.yml`), but never do that
on a real system. Video thumbnails need `gdkpixbufsink`, from GStreamer's
"good" plugins.

Screenshots of the main steps, frogr's log and the requests received by the
mock server are left in the work directory printed at the end. When a step
fails, a screenshot and a dump of the accessibility tree are saved there too.

Useful environment variables:

* `FROGR_TEST_WORKDIR`: work directory to use, instead of a temporary one.
* `FROGR_TEST_WRAPPER`: command to run frogr under (e.g. `valgrind`).
* `FROGR_TEST_WAYLAND`: run in a headless Wayland compositor (mutter) instead
  of Xvfb. Input can't be synthesized there, so only a reduced set of tests,
  using accessibility actions, is run.
* `FROGR_TEST_VERBOSE`: report slow waits and commands.
* `FROGR_TEST_ON_FAILURE`: Python file to run inside the test session when a
  step fails, with frogr still running (handy to investigate failures).
