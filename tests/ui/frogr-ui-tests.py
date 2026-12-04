#!/usr/bin/env python3
#
# frogr-ui-tests.py -- Drive frogr's UI through AT-SPI and check it works
#
# Copyright (C) 2026 Mario Sanchez Prada
#
# This program is free software; you can redistribute it and/or
# modify it under the terms of version 3 of the GNU General Public
# License as published by the Free Software Foundation.
#
# Not meant to be run directly: use run-ui-tests.sh, which sets up the
# headless session, the mock Flickr server and the environment.
#
# The tests run as a single scenario, in order, since later steps build
# on the state left by previous ones (authorized account, loaded
# pictures...). After every step frogr must still be running and must
# not have logged any unexpected warning. When a step fails, a
# screenshot and a dump of the accessibility tree are saved to the
# work directory and the remaining steps are skipped.

import json
import os
import re
import shutil
import struct
import subprocess
import sys
import time
import traceback
import urllib.request
import xml.etree.ElementTree as ET

import warnings

import gi
gi.require_version("Atspi", "2.0")
from gi.repository import Atspi, GLib  # noqa: E402

FROGR = sys.argv[1]
TESTS_DIR = os.path.dirname(os.path.realpath(__file__))
W = os.environ["FROGR_TEST_WORKDIR"]
FLICKR_URL = os.environ["FROGR_FLICKR_BASE_URL"]
MEDIA_DIR = os.path.join(W, "media")
PROJECT_FILE = os.path.join(W, "projects", "test-project.frogr")
CONFIG_DIR = os.path.join(os.environ["XDG_CONFIG_HOME"], "frogr")
GTK_MAJOR = 4 if "libgtk-4" in subprocess.run(["ldd", FROGR], capture_output=True,
                                              text=True).stdout else 3

TIMEOUT = 15

# Atspi.Action.get_action_name() is deprecated in favour of a method that
# PyGObject does not expose, so it is the only way to list actions.
warnings.filterwarnings("ignore", category=DeprecationWarning)

# Warnings that are not frogr's fault and can be safely ignored
IGNORED_WARNINGS = [
    r"atk-bridge: ",
    r"AT-SPI: ",
    r"dbind-WARNING",
    r"Unable to acquire session bus",
    r"Failed to load module \"(canberra|pk)-gtk-module\"",
    r"Unable to connect to the accessibility bus",
    r"GtkDialog mapped without a transient parent",
    r"Theme parsing error",
]


class TestFailure(Exception):
    pass


def log(msg):
    print(msg, flush=True)


def pump(seconds):
    """Waits while dispatching the D-Bus messages sent to us: when the
    accessibility bridge in frogr talks to this AT-SPI client, it blocks
    until it gets an answer (or times out after a while)."""
    context = GLib.MainContext.default()
    deadline = time.monotonic() + seconds
    while True:
        while context.iteration(False):
            pass
        if time.monotonic() >= deadline:
            break
        time.sleep(0.01)


def wait_until(predicate, timeout=TIMEOUT, what="condition"):
    deadline = time.monotonic() + timeout
    while True:
        try:
            result = predicate()
        except GLib.Error:
            result = None
        if result:
            if os.environ.get("FROGR_TEST_VERBOSE") and time.monotonic() - deadline + timeout > 2:
                log("      (waited %.1fs for %s)" % (time.monotonic() - deadline + timeout, what))
            return result
        if time.monotonic() > deadline:
            raise TestFailure("Timed out waiting for %s" % what)
        pump(0.1)


def run(*args, check=True):
    start = time.monotonic()
    output = subprocess.run(args, check=check, capture_output=True, text=True).stdout
    if os.environ.get("FROGR_TEST_VERBOSE") and time.monotonic() - start > 1:
        log("      (%s took %.1fs)" % (" ".join(args), time.monotonic() - start))
    return output


# Test media --------------------------------------------------------------

def _exif_segment(datetime_original, gps=None):
    """Builds a minimal EXIF APP1 segment, with a DateTimeOriginal tag
    and (optionally) a GPS position as (latitude, longitude)."""
    entries_ifd0 = []
    exif_ifd = []
    gps_ifd = []

    def rational(*values):
        return b"".join(struct.pack("<II", int(v * 10000), 10000) for v in values)

    date = datetime_original.encode() + b"\0"
    exif_ifd.append((0x9003, 2, len(date), date))
    if gps:
        lat, lon = gps
        gps_ifd.append((0x0001, 2, 2, b"N\0" if lat >= 0 else b"S\0"))
        gps_ifd.append((0x0002, 5, 3, rational(abs(lat), 0, 0)))
        gps_ifd.append((0x0003, 2, 2, b"E\0" if lon >= 0 else b"W\0"))
        gps_ifd.append((0x0004, 5, 3, rational(abs(lon), 0, 0)))

    # Layout: header(8) | IFD0 | EXIF IFD | GPS IFD | data
    def ifd_size(entries):
        return 2 + 12 * len(entries) + 4

    entries_ifd0.append((0x8769, 4, 1, None))  # ExifIFD pointer
    if gps:
        entries_ifd0.append((0x8825, 4, 1, None))  # GPS IFD pointer
    off_ifd0 = 8
    off_exif = off_ifd0 + ifd_size(entries_ifd0)
    off_gps = off_exif + ifd_size(exif_ifd)
    off_data = off_gps + (ifd_size(gps_ifd) if gps else 0)

    data = bytearray()

    def pack_ifd(entries, pointers):
        nonlocal data
        out = struct.pack("<H", len(entries))
        for tag, typ, count, value in entries:
            if value is None:
                out += struct.pack("<HHII", tag, typ, count, pointers[tag])
            elif len(value) <= 4:
                out += struct.pack("<HHI", tag, typ, count) + value.ljust(4, b"\0")
            else:
                out += struct.pack("<HHII", tag, typ, count, off_data + len(data))
                data += value
        return out + struct.pack("<I", 0)

    tiff = b"II*\0" + struct.pack("<I", off_ifd0)
    tiff += pack_ifd(entries_ifd0, {0x8769: off_exif, 0x8825: off_gps})
    tiff += pack_ifd(exif_ifd, {})
    if gps:
        tiff += pack_ifd(gps_ifd, {})
    tiff += bytes(data)
    payload = b"Exif\0\0" + tiff
    return b"\xff\xe1" + struct.pack(">H", len(payload) + 2) + payload


def make_jpeg(path, color, size, datetime_original, gps=None):
    run("magick", "-size", size, "plasma:%s-white" % color, "-quality", "85", path)
    with open(path, "rb") as f:
        jpeg = f.read()
    # Insert the EXIF segment right after SOI
    with open(path, "wb") as f:
        f.write(jpeg[:2] + _exif_segment(datetime_original, gps) + jpeg[2:])


def create_media():
    shutil.rmtree(MEDIA_DIR, ignore_errors=True)
    os.makedirs(MEDIA_DIR)
    os.makedirs(os.path.dirname(PROJECT_FILE), exist_ok=True)
    make_jpeg(os.path.join(MEDIA_DIR, "frog-c.jpg"), "green", "800x600", "2024:05:03 10:00:00",
              gps=(42.88, -8.54))
    make_jpeg(os.path.join(MEDIA_DIR, "frog-a.jpg"), "olive", "600x800", "2022:01:01 09:30:00")
    make_jpeg(os.path.join(MEDIA_DIR, "frog-b.jpg"), "lime", "1024x768", "2023:07:15 18:45:00")
    run("magick", "-size", "640x480", "gradient:blue-cyan", os.path.join(MEDIA_DIR, "pond.png"))
    subprocess.run(["gst-launch-1.0", "-q", "videotestsrc", "num-buffers=30", "!",
                    "video/x-raw,width=320,height=240,framerate=15/1", "!", "theoraenc", "!",
                    "oggmux", "!", "filesink",
                    "location=" + os.path.join(MEDIA_DIR, "tadpole.ogv")],
                   check=False, capture_output=True)


def media(name):
    return os.path.join(MEDIA_DIR, name)


# The application -------------------------------------------------------

class Frogr:
    def __init__(self, *args):
        self.log_path = os.path.join(W, "frogr.log")
        self.log_offset = os.path.getsize(self.log_path) if os.path.exists(self.log_path) else 0
        self.log_file = open(self.log_path, "a")
        wrapper = os.environ.get("FROGR_TEST_WRAPPER", "").split()
        env = dict(os.environ, G_MESSAGES_DEBUG=os.environ.get("G_MESSAGES_DEBUG", ""))
        self.proc = subprocess.Popen(wrapper + [FROGR] + list(args), stdout=self.log_file,
                                     stderr=subprocess.STDOUT, env=env)
        self.root = wait_until(self._find_root, timeout=30, what="frogr to show up in AT-SPI")
        self.window = wait_until(lambda: find(self.root, role="frame", timeout=0),
                                 what="frogr's main window")

    def _find_root(self):
        desktop = Atspi.get_desktop(0)
        for i in range(desktop.get_child_count()):
            app = desktop.get_child_at_index(i)
            try:
                if app and app.get_process_id() == self.proc.pid and app.get_child_count() > 0:
                    return app
            except GLib.Error:
                pass
        return None

    def alive(self):
        return self.proc.poll() is None

    def new_log(self):
        with open(self.log_path, errors="replace") as f:
            f.seek(self.log_offset)
            return f.read()

    def check_health(self):
        if not self.alive():
            raise TestFailure("frogr is not running anymore (exit code %s)" % self.proc.returncode)
        problems = []
        for line in self.new_log().splitlines():
            if re.search(r"(CRITICAL|WARNING|ERROR) \*\*|AddressSanitizer|runtime error:", line):
                if not any(re.search(p, line) for p in IGNORED_WARNINGS):
                    problems.append(line)
        if problems:
            raise TestFailure("Unexpected messages in frogr's log:\n  " + "\n  ".join(problems))

    def quit(self, timeout=TIMEOUT):
        try:
            wait_until(lambda: self.proc.poll() is not None, timeout, "frogr to quit")
        except TestFailure:
            with open("/proc/%d/stat" % self.proc.pid) as f:
                fields = f.read().rsplit(")", 1)[1].split()
            state, cpu_ticks = fields[0], int(fields[11]) + int(fields[12])
            self.proc.kill()
            raise TestFailure("frogr did not quit (process state %s, %d CPU ticks)" % (state, cpu_ticks))
        if self.proc.returncode != 0:
            raise TestFailure("frogr exited with code %d" % self.proc.returncode)

    def kill(self):
        if self.alive():
            self.proc.kill()
            self.proc.wait()


# AT-SPI helpers ---------------------------------------------------------

def _children(acc):
    try:
        return [acc.get_child_at_index(i) for i in range(acc.get_child_count())]
    except GLib.Error:
        return []


def accessible_name(acc):
    """The name of an accessible or, if it has none, the text of its label
    (some GTK 4 widgets, like menu items, only expose the latter)"""
    name = acc.get_name()
    if name:
        return name
    for relation in acc.get_relation_set():
        if relation.get_relation_type() == Atspi.RelationType.LABELLED_BY:
            for i in range(relation.get_n_targets()):
                target = relation.get_target(i)
                try:
                    text = target.get_name() or Atspi.Text.get_text(target, 0, -1)
                except GLib.Error:
                    text = None
                if text:
                    return text
    return ""


def _matches(acc, role, name, pred):
    try:
        if role and acc.get_role_name() != role:
            return False
        if name is not None:
            acc_name = accessible_name(acc)
            if isinstance(name, re.Pattern):
                if not name.search(acc_name):
                    return False
            elif acc_name.replace("_", "") != name:
                return False
        if pred and not pred(acc):
            return False
        return True
    except GLib.Error:
        return False


def find_all(root, role=None, name=None, pred=None, showing=True):
    found = []
    stack = [root]
    while stack:
        acc = stack.pop(0)
        if acc is None:
            continue
        if showing and acc is not root and not is_showing(acc):
            continue
        if acc is not root and _matches(acc, role, name, pred):
            found.append(acc)
        stack.extend(_children(acc))
    return found


def find(root, role=None, name=None, pred=None, timeout=TIMEOUT, showing=True):
    def lookup():
        result = find_all(root, role, name, pred, showing)
        return result[0] if result else None
    if timeout == 0:
        return lookup()
    what = "%s %r" % (role or "element", name.pattern if isinstance(name, re.Pattern) else name)
    return wait_until(lookup, timeout, what)


def gone(root, role=None, name=None, timeout=TIMEOUT):
    what = "%s %r to go away" % (role or "element", name)
    wait_until(lambda: not find_all(root, role, name), timeout, what)


def has_state(acc, state):
    try:
        return acc.get_state_set().contains(state)
    except GLib.Error:
        return False


def is_showing(acc):
    return has_state(acc, Atspi.StateType.SHOWING)


def is_checked(acc):
    return has_state(acc, Atspi.StateType.CHECKED) or has_state(acc, Atspi.StateType.PRESSED)


def is_sensitive(acc):
    return has_state(acc, Atspi.StateType.SENSITIVE)


def extents(acc):
    """Window-relative extents (only asked to accessibles implementing
    the Component interface, the bridge complains loudly otherwise)"""
    if not acc.is_component():
        return Atspi.Rect()
    return acc.get_extents(Atspi.CoordType.WINDOW)


def window_of(acc):
    while acc is not None:
        parent = acc.get_parent()
        if parent is not None and parent.get_role_name() == "application":
            return acc
        acc = parent
    return None


def toplevels(app):
    return [w for w in _children(app.root) if w and is_showing(w)]


def wait_window(app, name, role=None):
    return wait_until(lambda: next((w for w in toplevels(app) if _matches(w, role, name, None)), None),
                      what="window %r" % name)


def wait_alert(app, text):
    """Message dialogs are named after their type, so find them by their text"""
    return wait_until(lambda: next((w for w in toplevels(app)
                                    if w.get_role_name() in ("alert", "dialog")
                                    and find_all(w, role="label", name=text)), None),
                      what="message dialog %r" % (text.pattern if isinstance(text, re.Pattern) else text))


def alert_shown(app, text):
    return any(w.get_role_name() in ("alert", "dialog") and
               find_all(w, role="label", name=re.compile(text)) for w in toplevels(app))


def wait_window_gone(app, name):
    wait_until(lambda: not any(_matches(w, None, name, None) for w in toplevels(app)),
               what="window %r to close" % name)


# Input ------------------------------------------------------------------

def _xwindow_for(app, window_acc):
    """The X window for a toplevel accessible, matched by its title"""
    title = window_acc.get_name() or ""
    ids = run("xdotool", "search", "--all", "--onlyvisible", "--pid", str(app.proc.pid),
              "--name", "^%s$" % re.escape(title), check=False).split()
    if ids:
        return ids[-1]
    # Titles don't always match the accessible names (e.g. message dialogs):
    # look for a window of the same size instead
    ids = run("xdotool", "search", "--all", "--onlyvisible", "--pid", str(app.proc.pid),
              check=False).split()
    ext = extents(window_acc)
    for xid in reversed(ids):
        geometry = run("xdotool", "getwindowgeometry", xid, check=False)
        size = re.search(r"Geometry: (\d+)x(\d+)", geometry)
        if size and (int(size.group(1)), int(size.group(2))) == (ext.width, ext.height):
            return xid
    return ids[-1] if ids else None


def _screen_position(app, acc):
    if GTK_MAJOR == 3:
        # GTK 3 knows where its windows are, popups included
        ext = acc.get_extents(Atspi.CoordType.SCREEN)
        return ext.x + ext.width // 2, ext.y + ext.height // 2
    window = window_of(acc)
    ext = extents(acc)
    xid = _xwindow_for(app, window)
    geometry = run("xdotool", "getwindowgeometry", xid)
    x, y = map(int, re.search(r"Position: (-?\d+),(-?\d+)", geometry).groups())
    return x + ext.x + ext.width // 2, y + ext.y + ext.height // 2


def visible_xwindows(app):
    # Popups in GTK 4 (like tooltips) don't set _NET_WM_PID, so look for
    # all of them: frogr is the only application in the display anyway
    return set(run("xdotool", "search", "--onlyvisible", "--name", "", check=False).split())


def focus_window(app, window_acc):
    xid = _xwindow_for(app, window_acc)
    if xid:
        run("xdotool", "windowraise", xid, "windowfocus", "--sync", xid, check=False)
        pump(0.2)


def click(app, acc, button=1, double=False):
    pump(0.2)
    x, y = _screen_position(app, acc)
    window = window_of(acc)
    # Don't focus popups (menus, completions...): they would go away
    if window.get_role_name() != "window":
        focus_window(app, window)
    run("xdotool", "mousemove", str(x), str(y))
    pump(0.15)
    run("xdotool", "click", "--repeat", "2" if double else "1", "--delay", "80", str(button))
    pump(0.3)


def click_until(app, acc, predicate, what, attempts=3):
    """Clicks until something happens. Without a window manager, the
    first click on a window that was just focused is sometimes lost."""
    for attempt in range(attempts):
        click(app, acc)
        try:
            return wait_until(predicate, timeout=3, what=what)
        except TestFailure:
            if attempt == attempts - 1:
                raise


def hover(app, acc):
    x, y = _screen_position(app, acc)
    run("xdotool", "mousemove", str(x - 1), str(y - 1))
    pump(0.1)
    run("xdotool", "mousemove", str(x), str(y))


def action_names(acc):
    if not acc.is_action():
        return []
    return [Atspi.Action.get_action_name(acc, i) for i in range(Atspi.Action.get_n_actions(acc))]


def activate(acc, wanted_actions=("click", "press", "activate", "toggle")):
    """Performs the default action on a widget, through AT-SPI"""
    names = action_names(acc)
    n = len(names)
    for wanted in wanted_actions:
        if wanted in names:
            acc.do_action(names.index(wanted))
            pump(0.3)
            return
    if n:
        acc.do_action(0)
        pump(0.3)
        return
    # Some GTK 4 widgets (e.g. check buttons) expose no actions: click them
    click(ctx.app, acc)


def key(app, combo, window=None):
    if window is not None:
        focus_window(app, window)
    run("xdotool", "key", "--clearmodifiers", "--delay", "50", combo)
    pump(0.3)


def key_until(app, combo, predicate, what, attempts=3):
    """Like click_until(), for key presses (which can get lost after drag
    and drop, for instance)"""
    for attempt in range(attempts):
        key(app, combo, app.window)
        try:
            return wait_until(predicate, timeout=3, what=what)
        except TestFailure:
            if attempt == attempts - 1:
                raise


def type_path_in_file_chooser(app, chooser, path):
    """Types the full path of a file to open in a file chooser"""
    if GTK_MAJOR == 3:
        key(app, "ctrl+l", chooser)
        type_text(path)
    else:
        # GTK 4 opens the location entry as soon as a "/" is typed, but its
        # autocompletion gets in the way when typing fast, so set the text
        focus_window(app, chooser)
        type_text("/")
        entry = find(chooser, pred=lambda a: a.get_role_name() in ("text", "entry")
                     and has_state(a, Atspi.StateType.EDITABLE))
        Atspi.EditableText.set_text_contents(entry, path)
    pump(0.5)
    key(app, "Return")


def type_text(text):
    run("xdotool", "type", "--delay", "30", text)
    pump(0.2)


def set_text(app, entry, text):
    """Replaces the contents of a text entry, typing like a user would"""
    focus_window(app, window_of(entry))
    try:
        entry.grab_focus()
    except GLib.Error:
        # Not implemented by GTK 4: click on it, like a user would
        click(app, entry)
    wait_until(lambda: has_state(entry, Atspi.StateType.FOCUSED) or
               find_all(entry, pred=lambda a: has_state(a, Atspi.StateType.FOCUSED)),
               what="entry to be focused")
    run("xdotool", "key", "--clearmodifiers", "ctrl+a", "BackSpace")
    type_text(text)


def text_of(acc):
    try:
        return Atspi.Text.get_text(acc, 0, -1)
    except (GLib.Error, AttributeError):
        return acc.get_name()


def button(root, label, timeout=TIMEOUT):
    return find(root, role="push button", name=label, timeout=timeout) \
        if find_all(root, role="push button", name=label) \
        else find(root, pred=lambda a: a.get_role_name() in ("push button", "button") and
                  _matches(a, None, label, None), timeout=timeout)


def labelled(root, label, roles=("text", "entry", "combo box", "spin button")):
    """Finds a widget by the text of the label pointing to it"""
    lab = find(root, role="label", name=label)
    for relation in lab.get_relation_set():
        if relation.get_relation_type() == Atspi.RelationType.LABEL_FOR:
            return relation.get_target(0)
    # No relation: take the first widget of the right kind after the label
    widgets = find_all(window_of(lab), pred=lambda a: a.get_role_name() in roles)
    lx = extents(lab)
    for widget in widgets:
        wx = extents(widget)
        if wx.y + wx.height > lx.y and wx.x + wx.width > lx.x:
            return widget
    raise TestFailure("Nothing found for label %r" % label)


# Menus ------------------------------------------------------------------

def close_main_window(app):
    """Closes the main window, which quits the application"""
    close = find(app.window, name="Close",
                 pred=lambda a: a.get_role_name() in ("push button", "button"))
    click(app, close)


def open_main_menu(app):
    menu_button = find(app.window, name=re.compile("^(Main )?Menu$"),
                       pred=lambda a: a.get_role_name() in ("toggle button", "push button", "button"))
    click_until(app, menu_button, lambda: menu_item(app, "Preferences…", timeout=0),
                "the main menu")


# Items in menus (popovers, actually) are exposed with different roles
MENU_ITEM_ROLES = ("menu item", "check menu item", "radio menu item", "menu",
                   "button", "push button", "check box", "radio button", "toggle button")


def menu_item(app, label, timeout=TIMEOUT):
    return find(app.root, name=label, timeout=timeout,
                pred=lambda a: a.get_role_name() in MENU_ITEM_ROLES)


def choose_menu_item(app, *path):
    """Opens the main menu and activates the item at the given path"""
    open_main_menu(app)
    for label in path[:-1]:
        activate(menu_item(app, label))
    activate(menu_item(app, path[-1]))
    pump(0.3)
    # Menus stay open after toggling check and radio items
    if menu_item(app, path[-1], timeout=0):
        key(app, "Escape")
        wait_until(lambda: not menu_item(app, path[-1], timeout=0), what="the menu to close")


# Main view --------------------------------------------------------------

def picture_items(app):
    """The accessibles of the thumbnails shown in the main view"""
    view = picture_view(app, timeout=0)
    if view is None:
        return []
    return [c for c in _children(view) if c and c.get_role_name() in ("icon", "table cell")]


def picture_view(app, timeout=TIMEOUT):
    # A GtkIconView in GTK 3, a GtkGridView in GTK 4
    return find(app.window, pred=lambda a: a.get_role_name() in ("layered pane", "table"),
                timeout=timeout)


def wait_n_pictures(app, n):
    wait_until(lambda: len(picture_items(app)) == n, what="%d pictures in the main view" % n)


def select_pictures(app, *indexes):
    view = picture_view(app)
    view.clear_selection()
    for index in indexes:
        view.select_child(index)
    pump(0.3)


def status_text(app):
    bar = find(app.window, pred=lambda a: a.get_role_name() in ("status bar", "label") and
               bool(re.search("Connected|Not connected", a.get_name() or "")))
    return bar.get_name()


# Checks -----------------------------------------------------------------

def flickr_requests(path_suffix=None, method=None):
    requests = []
    with open(os.path.join(W, "flickr-requests.log")) as f:
        for line in f:
            entry = json.loads(line)
            if path_suffix and not entry["path"].endswith(path_suffix):
                continue
            if method and entry["params"].get("method") != method:
                continue
            requests.append(entry)
    return requests


def opened_uris():
    with open(os.path.join(W, "opened-uris.log")) as f:
        return [line.strip() for line in f if line.strip()]


def load_project():
    with open(PROJECT_FILE) as f:
        return json.load(f)


def project_picture(project, filename):
    """The properties of a picture in the project, with default values
    filled in (properties with their default value are not saved)"""
    defaults = {"title": "", "description": "", "tags-string": "", "is-public": False,
                "is-family": False, "is-friend": False, "safety-level": 0, "content-type": 0,
                "license": -1, "show-in-search": False, "send-location": False,
                "photosets": [], "groups": []}
    for picture in project["data"]["pictures"]:
        if picture["fileuri"].endswith("/" + filename):
            return dict(defaults, **picture)
    raise TestFailure("%s not found in the project file" % filename)


def expect(condition, message):
    if not condition:
        raise TestFailure(message)


def screenshot(name):
    path = os.path.join(W, name + ".png")
    subprocess.run(["import", "-window", "root", path], check=False, capture_output=True)
    return path


def dump_tree(app, path):
    with open(path, "w") as f:
        def dump(acc, depth):
            try:
                ext = extents(acc)
                f.write("%s%s %r [%d,%d %dx%d]%s\n" % (
                    "  " * depth, acc.get_role_name(), acc.get_name(), ext.x, ext.y,
                    ext.width, ext.height, "" if is_showing(acc) else " (hidden)"))
            except GLib.Error as e:
                f.write("%s<error %s>\n" % ("  " * depth, e))
                return
            for child in _children(acc):
                if child is not None and depth < 30:
                    dump(child, depth + 1)
        dump(app.root, 0)


# The scenario -----------------------------------------------------------

STEPS = []


def step(func):
    STEPS.append(func)
    return func


class Context:
    app = None


ctx = Context()


@step
def startup_asks_for_authorization():
    """First run: frogr asks for authorization"""
    ctx.app = Frogr()
    app = ctx.app
    alert = wait_alert(app, re.compile("Please press the button to authorize"))
    expect("Not connected to Flickr" in status_text(app), "Unexpected status: " + status_text(app))
    screenshot("01-startup")
    activate(button(alert, "OK"))


@step
def authorize_account():
    """Authorization: the auth URL is opened and the verification code accepted"""
    app = ctx.app
    dialog = wait_window(app, "Authorize frogr", role="dialog")
    find(dialog, role="label", name="Enter verification code:")
    wait_until(lambda: any("/services/oauth/authorize?oauth_token=request-token" in uri
                           and "perms=write" in uri for uri in opened_uris()),
               what="the authorization URL to be opened")
    entries = find_all(dialog, pred=lambda a: a.get_role_name() in ("text", "entry"))
    expect(len(entries) == 3, "Expected 3 entries for the verification code, got %d" % len(entries))
    # Letters must be filtered out of the verification code
    for entry, code in zip(entries, ["1a2b3", "456", "789"]):
        set_text(app, entry, code)
    expect(text_of(entries[0]) == "123", "Non-digits not filtered: %r" % text_of(entries[0]))
    activate(button(dialog, "Close"))
    wait_until(lambda: "Connected as frogrtester" in status_text(app), what="the account to be connected")
    access = flickr_requests("/oauth/access_token")
    expect(access and access[-1]["params"].get("oauth_verifier") == "123-456-789",
           "Wrong verification code sent: %r" % access)
    wait_until(lambda: flickr_requests(method="flickr.groups.pools.getGroups")
               and flickr_requests(method="flickr.photosets.getList")
               and flickr_requests(method="flickr.tags.getListUser"),
               what="sets, groups and tags to be fetched")
    wait_until(lambda: os.path.exists(os.path.join(CONFIG_DIR, "accounts.xml")),
               what="accounts.xml to be saved")
    screenshot("02-authorized")


@step
def accounts_menu():
    """The main menu lists the authorized account"""
    app = ctx.app
    open_main_menu(app)
    activate(menu_item(app, "Accounts"))
    menu_item(app, "frogrtester")
    screenshot("03-accounts-menu")
    key(app, "Escape")
    key(app, "Escape")
    pump(0.3)


@step
def restart_with_pictures():
    """Pictures and videos passed in the command line are loaded on start"""
    app = ctx.app
    close_main_window(app)
    app.quit()
    files = [media("frog-c.jpg"), media("frog-a.jpg"), media("frog-b.jpg")]
    if os.path.exists(media("tadpole.ogv")):
        files.append(media("tadpole.ogv"))
    ctx.app = app = Frogr(*files)
    wait_n_pictures(app, len(files))
    wait_until(lambda: re.search(r"%d files to upload" % len(files), status_text(app)),
               what="the status bar to count the pictures")
    expect("Connected as frogrtester" in status_text(app), "Account not restored on start")
    ctx.n_pictures = len(files)
    screenshot("04-pictures-loaded")


@step
def add_pictures_with_file_chooser():
    """Add pictures through the file chooser"""
    app = ctx.app
    key(app, "ctrl+l", app.window)
    chooser = wait_window(app, "Select a Picture")
    type_path_in_file_chooser(app, chooser, media("pond.png"))
    wait_window_gone(app, "Select a Picture")
    ctx.n_pictures += 1
    wait_n_pictures(app, ctx.n_pictures)


@step
def remove_pictures():
    """Remove the selected pictures with the Delete key and the menu"""
    app = ctx.app
    items = picture_items(app)
    view = picture_view(app)
    click_until(app, items[-1], lambda: view.get_n_selected_children() == 1, "a selected picture")
    ctx.n_pictures -= 1
    key_until(app, "Delete", lambda: len(picture_items(app)) == ctx.n_pictures,
              "%d pictures in the main view" % ctx.n_pictures)


@step
def selection_with_mouse():
    """Click, Ctrl+click and Shift+click to select pictures"""
    app = ctx.app
    view = picture_view(app)
    items = picture_items(app)
    click(app, items[0])
    wait_until(lambda: view.get_n_selected_children() == 1, what="one selected picture")
    run("xdotool", "keydown", "ctrl")
    click(app, items[2])
    run("xdotool", "keyup", "ctrl")
    wait_until(lambda: view.get_n_selected_children() == 2, what="two selected pictures")
    click(app, items[0])
    run("xdotool", "keydown", "shift")
    click(app, items[2])
    run("xdotool", "keyup", "shift")
    wait_until(lambda: view.get_n_selected_children() == 3, what="three selected pictures")
    # Clicking on an empty area clears the selection
    vx = extents(view)
    x, y = _screen_position(app, view)
    run("xdotool", "mousemove", str(x), str(y + vx.height // 2 - 10), "click", "1")
    wait_until(lambda: view.get_n_selected_children() == 0, what="selection to be cleared")


@step
def context_menu():
    """Right-click on a picture shows the context menu"""
    app = ctx.app
    items = picture_items(app)
    click(app, items[1], button=3)
    item = menu_item(app, "Edit Details…")
    menu_item(app, "Open in External Viewer")
    screenshot("05-context-menu")
    activate(item)
    dialog = wait_window(app, "Edit Picture Details")
    activate(button(dialog, "Cancel"))
    wait_window_gone(app, "Edit Picture Details")


@step
def edit_details():
    """Edit a picture's details, with a double-click"""
    app = ctx.app
    items = picture_items(app)
    click(app, items[0])
    click(app, items[0], double=True)
    dialog = wait_window(app, "Edit Picture Details")
    screenshot("06-details-dialog")
    set_text(app, labelled(dialog, "Title:"), "Green frog")
    set_text(app, labelled(dialog, "Description:"), "A frog in a pond")
    set_text(app, labelled(dialog, "Tags:"), "frog po")
    # Tags are autocompleted from the ones fetched from Flickr
    suggestion = find(app.root, name="pond", pred=is_completion)
    screenshot("07-tags-completion")
    if GTK_MAJOR == 3:
        click(app, suggestion)
    else:
        # GTK 4 does not report the right position for things in popovers,
        # but the list of suggestions is right below the entry, aligned to
        # its start, so click on its first row from there
        entry = labelled(dialog, "Tags:")
        x, y = _screen_position(app, entry)
        ext = extents(entry)
        px, py = x - ext.width // 2 + 30, y + ext.height // 2 + 21
        # Without a window manager, the first click on a popup that was
        # just shown is sometimes lost, so retry, clicking like a person
        # would: moving into the popup first, and holding the button
        for attempt in range(3):
            run("xdotool", "mousemove", str(px), str(py))
            pump(0.3)
            run("xdotool", "mousemove", str(px + 2), str(py))
            pump(0.3)
            run("xdotool", "mousedown", "1")
            pump(0.1)
            run("xdotool", "mouseup", "1")
            try:
                wait_until(lambda: text_of(entry).strip() == "frog pond", timeout=3,
                           what="the tag to be autocompleted")
                break
            except TestFailure:
                if attempt == 2:
                    raise
    wait_until(lambda: text_of(labelled(dialog, "Tags:")).strip() == "frog pond",
               what="the tag to be autocompleted")
    # Family and friends only make sense for private pictures
    family = find(dialog, name="Family", pred=lambda a: "check" in a.get_role_name())
    expect(is_sensitive(family), "'Family' should be sensitive for private pictures")
    activate(find(dialog, name="Public", pred=lambda a: "radio" in a.get_role_name()))
    wait_until(lambda: not is_sensitive(family), what="'Family' to be insensitive")
    activate(find(dialog, name="Screenshot", pred=lambda a: "radio" in a.get_role_name()))
    activate(find(dialog, name="Restricted", pred=lambda a: "radio" in a.get_role_name()))
    combo = find(dialog, role="combo box")
    choose_combo_item(app, combo, "CC Attribution-ShareAlike")
    activate(find(dialog, name="Set Geolocation Information", pred=lambda a: "check" in a.get_role_name()))
    screenshot("07-details-edited")
    activate(button(dialog, "Edit"))
    wait_window_gone(app, "Edit Picture Details")


def is_completion (acc):
    """Whether the accessible is a suggestion in a list of completions"""
    if acc.get_role_name() not in ("table cell", "label", "list item"):
        return False
    # GTK 3 shows them in a tree view in a popup window, GTK 4 in a list
    # view in a popover attached to the entry
    parent = acc.get_parent()
    while parent is not None:
        if parent.get_role_name() in ("list", "list box") or \
           (parent.get_role_name() == "table" and window_of(parent).get_role_name() == "window"):
            return True
        parent = parent.get_parent()
    return False


def choose_combo_item(app, combo, label):
    def popup_item():
        return find(app.root, name=label, timeout=0,
                    pred=lambda a: a.get_role_name() in ("menu item", "list item", "label"))
    item = click_until(app, combo, popup_item, "the combo box popup")
    if GTK_MAJOR == 3:
        # Items in the popup report coordinates relative to the popup, but
        # their parent is the combo box, so they can't be clicked reliably
        activate(item)
    else:
        # GTK 4 does not report the right position for things in popovers,
        # so move to the item with the keyboard, from the selected one
        popup_list = item
        while popup_list.get_role_name() != "list":
            popup_list = popup_list.get_parent()
        items = [accessible_name(a) for a in find_all(popup_list, role="label")]
        current = next((i for i, name in enumerate(items)
                        if find_all(combo, role="label", name=name)), 0)
        target = items.index(label)
        for i in range(abs(target - current)):
            key(app, "Down" if target > current else "Up")
        key(app, "Return")
    wait_until(lambda: label in (combo.get_name() or "") or
               find_all(combo, name=label), what="combo box to show %r" % label)


@step
def edit_details_multiple():
    """Edit the details of several pictures at once"""
    app = ctx.app
    select_pictures(app, 1, 2)
    key(app, "ctrl+d", app.window)
    dialog = wait_window(app, "Edit Picture Details")
    set_text(app, labelled(dialog, "Description:"), "Same description")
    activate(find(dialog, name="Friends", pred=lambda a: "check" in a.get_role_name()))
    activate(button(dialog, "Edit"))
    wait_window_gone(app, "Edit Picture Details")


@step
def add_tags():
    """Add tags to all the pictures"""
    app = ctx.app
    select_pictures(app, *range(ctx.n_pictures))
    key(app, "ctrl+t", app.window)
    dialog = wait_window(app, "Add Tags")
    entry = find(dialog, pred=lambda a: a.get_role_name() in ("text", "entry"))
    set_text(app, entry, "summer green")
    activate(button(dialog, "Add"))
    wait_window_gone(app, "Add Tags")


@step
def add_to_existing_set():
    """Add pictures to an existing photoset"""
    app = ctx.app
    select_pictures(app, 0, 1)
    key(app, "ctrl+p", app.window)
    dialog = wait_window(app, "Add to Sets")
    toggle_list_row(app, dialog, "Holidays")
    screenshot("08-add-to-set")
    activate(button(dialog, "Add"))
    wait_window_gone(app, "Add to Sets")


@step
def add_to_new_set():
    """Add pictures to a new photoset"""
    app = ctx.app
    select_pictures(app, 2)
    key(app, "ctrl+shift+p", app.window)
    dialog = wait_window(app, "Create New Set")
    set_text(app, labelled(dialog, "Title:"), "Tadpoles")
    set_text(app, labelled(dialog, "Description:"), "Before they were frogs")
    activate(button(dialog, "Add"))
    wait_window_gone(app, "Create New Set")


@step
def add_to_group():
    """Add pictures to a group"""
    app = ctx.app
    select_pictures(app, 0)
    key(app, "ctrl+g", app.window)
    dialog = wait_window(app, "Add to Groups")
    toggle_list_row(app, dialog, "Frog Lovers")
    activate(button(dialog, "Add"))
    wait_window_gone(app, "Add to Groups")


def toggle_list_row(app, dialog, row_name):
    """Toggles the check box of the row showing the given name"""
    cell = find(dialog, name=row_name, pred=lambda a: a.get_role_name() in ("table cell", "label"))
    # The toggle is the left-most cell/check box in the same row
    cy = extents(cell).y + extents(cell).height // 2
    candidates = [a for a in find_all(dialog, pred=lambda a: a.get_role_name() in ("check box",
                                                                                 "table cell"))
                  if extents(a).y <= cy <= extents(a).y + extents(a).height]
    toggle = min(candidates, key=lambda a: extents(a).x)
    checkable = has_state(toggle, Atspi.StateType.CHECKABLE)
    was_checked = is_checked(toggle)
    if GTK_MAJOR == 3:
        click(app, toggle)
    else:
        # GTK 4 does not report positions precise enough to click on a check
        # box: focus the list and activate the row with the keyboard instead
        check_boxes = sorted(find_all(dialog, role="check box"), key=lambda a: extents(a).y)
        row = [extents(a).y for a in check_boxes].index(extents(toggle).y)
        click(app, find(dialog, role="tree table"))
        key(app, "Home")
        for i in range(row):
            key(app, "Down")
        key(app, "Return")
    if checkable:
        wait_until(lambda: is_checked(toggle) != was_checked, what="%r to be toggled" % row_name)


@step
def sort_and_tooltips():
    """Sorting options and tooltips"""
    app = ctx.app
    choose_menu_item(app, "Sort Elements", "By Title")
    choose_menu_item(app, "Sort Elements", "Reversed Order")
    choose_menu_item(app, "Sort Elements", "By Date Taken")
    choose_menu_item(app, "Sort Elements", "Reversed Order")
    # Hovering a picture shows a tooltip with its details (tooltips are not
    # exposed through AT-SPI, so look for a new window showing up instead)
    windows = visible_xwindows(app)
    for attempt in range(3):
        # Tooltips need some pointer motion after using the keyboard
        hover(app, picture_items(app)[0])
        try:
            wait_until(lambda: visible_xwindows(app) - windows, timeout=5, what="a tooltip")
            break
        except TestFailure:
            if attempt == 2:
                raise
    screenshot("09-tooltip")
    choose_menu_item(app, "Enable Tooltips")
    choose_menu_item(app, "Sort Elements", "As Loaded")
    settings = ET.parse(os.path.join(CONFIG_DIR, "settings.xml")).getroot()
    expect(settings.findtext(".//enable-tooltips") == "0",
           "Tooltips setting not saved: %r" % settings.findtext(".//enable-tooltips"))
    choose_menu_item(app, "Enable Tooltips")


@step
def open_in_external_viewer():
    """Open a picture in the external viewer"""
    app = ctx.app
    select_pictures(app, 0)
    key(app, "ctrl+v", app.window)
    wait_until(lambda: any(uri.endswith("frog-c.jpg") for uri in opened_uris()),
               what="the picture to be opened in the external viewer")


@step
def save_project():
    """Save the project, and check the details edited so far"""
    app = ctx.app
    save_project_as(app, PROJECT_FILE)
    wait_until(lambda: os.path.exists(PROJECT_FILE), what="the project file to be saved")
    project = load_project()
    frog = project_picture(project, "frog-c.jpg")
    expect(frog["title"] == "Green frog", "Title not saved: %r" % frog["title"])
    expect(frog["description"] == "A frog in a pond", "Description: %r" % frog["description"])
    expect(set(frog["tags-string"].split()) == {"frog", "pond", "summer", "green"},
           "Tags: %r" % frog["tags-string"])
    expect(frog["is-public"] and not frog["is-family"] and not frog["is-friend"],
           "Visibility: %r" % frog)
    expect(frog["content-type"] == 2 and frog["safety-level"] == 3, "Content/safety: %r" % frog)
    expect(frog["license"] == 5, "License: %r" % frog["license"])
    expect(frog["send-location"], "Geolocation not enabled: %r" % frog)
    expect(frog["photosets"] == ["72157600000000001"], "Sets: %r" % frog["photosets"])
    expect(frog["groups"] == ["11111111@N01"], "Groups: %r" % frog["groups"])
    second = project_picture(project, "frog-a.jpg")
    third = project_picture(project, "frog-b.jpg")
    for picture in (second, third):
        expect(picture["description"] == "Same description", "Description: %r" % picture)
        expect(picture["is-friend"] and not picture["is-public"], "Visibility: %r" % picture)
    new_sets = [s for s in project["data"]["photosets"] if s["title"] == "Tadpoles"]
    expect(new_sets and third["photosets"] == [new_sets[0]["local-id"]], "New set: %r" % third)
    expect("Green frog" in app.window.get_name() or
           find_all(app.window, name=re.compile("test-project")),
           "Project name not shown in the title")


def save_project_as(app, path):
    key(app, "ctrl+shift+s", app.window)
    chooser = wait_window(app, "Select Destination")
    name = find(chooser, pred=lambda a: a.get_role_name() in ("text", "entry") and
                "Untitled Project" in (text_of(a) or ""))
    set_text(app, name, path)
    key(app, "Return")
    wait_window_gone(app, "Select Destination")


@step
def replace_project():
    """Saving without the extension asks before replacing another project"""
    app = ctx.app
    mtime = os.stat(PROJECT_FILE).st_mtime_ns
    # The extension is added after the file chooser has been closed
    save_project_as(app, PROJECT_FILE[:-len(".frogr")])
    alert = wait_alert(app, re.compile("already exists"))
    activate(button(alert, "Cancel"))
    wait_until(lambda: not alert_shown(app, "already exists"), what="the question to go away")
    pump(1)
    expect(os.stat(PROJECT_FILE).st_mtime_ns == mtime, "The project was replaced anyway")
    save_project_as(app, PROJECT_FILE[:-len(".frogr")])
    alert = wait_alert(app, re.compile("already exists"))
    activate(button(alert, "Replace"))
    wait_until(lambda: os.stat(PROJECT_FILE).st_mtime_ns != mtime, what="the project to be replaced")
    expect(not os.path.exists(PROJECT_FILE[:-len(".frogr")]), "A file without extension was saved")


@step
def open_project():
    """Remove everything and open the saved project again"""
    app = ctx.app
    select_pictures(app, *range(ctx.n_pictures))
    key(app, "Delete", app.window)
    wait_n_pictures(app, 0)
    find(app.window, role="label", name="No pictures loaded")
    open_project_file(app)
    screenshot("10-project-loaded")


def open_project_file(app):
    key(app, "ctrl+o", app.window)
    chooser = wait_window(app, "Select File")
    type_path_in_file_chooser(app, chooser, PROJECT_FILE)
    wait_window_gone(app, "Select File")
    wait_n_pictures(app, ctx.n_pictures)


@step
def upload_pictures():
    """Upload everything, including sets, groups and licenses"""
    app = ctx.app
    key(app, "ctrl+u", app.window)
    # Uploaded pictures are removed from the view
    wait_n_pictures(app, 0)
    wait_until(lambda: len(flickr_requests("/upload")) == ctx.n_pictures, timeout=60,
               what="all the pictures to be uploaded")
    wait_until(lambda: "Connected as" in status_text(app) and
               not find_all(app.root, role="progress bar"), timeout=30,
               what="the upload to finish")
    uploads = {os.path.basename(r["params"]["photo"].split()[1].rstrip(",")): r["params"]
               for r in flickr_requests("/upload")}
    frog = uploads["frog-c.jpg"]
    expect(frog["title"] == "Green frog" and frog["is_public"] == "1" and frog["is_family"] == "0",
           "Wrong upload parameters: %r" % frog)
    expect(set(frog["tags"].split()) == {"frog", "pond", "summer", "green"}, "Tags: %r" % frog)
    expect(frog["content_type"] == "2" and frog["safety_level"] == "3", "Types: %r" % frog)
    expect(flickr_requests(method="flickr.photosets.addPhoto"), "Not added to a photoset")
    created = flickr_requests(method="flickr.photosets.create")
    expect(created and created[0]["params"]["title"] == "Tadpoles", "Set not created: %r" % created)
    expect(flickr_requests(method="flickr.groups.pools.add"), "Not added to a group")
    licenses = flickr_requests(method="flickr.photos.licenses.setLicense")
    expect(licenses and licenses[0]["params"]["license_id"] == "5", "License: %r" % licenses)
    expect(flickr_requests(method="flickr.photos.geo.setLocation"), "Location not set")


@step
def cancel_upload():
    """Cancel an upload in progress"""
    app = ctx.app
    open_project_file(app)
    urllib.request.urlopen(FLICKR_URL.replace("/services", "/_control?upload_delay=5")).read()
    uploaded = len(flickr_requests("/upload"))
    key(app, "ctrl+u", app.window)
    progress = wait_until(lambda: next((w for w in toplevels(app)
                                        if find_all(w, role="progress bar")), None),
                          what="the progress dialog")
    screenshot("11-uploading")
    activate(button(progress, "Cancel"))
    wait_until(lambda: not find_all(app.root, role="progress bar"), what="progress dialog to go away")
    urllib.request.urlopen(FLICKR_URL.replace("/services", "/_control?upload_delay=0")).read()
    pump(6)
    expect(len(flickr_requests("/upload")) <= uploaded + 1, "Upload was not cancelled")
    wait_until(lambda: "Connected as" in status_text(app), what="status bar back to normal")
    # The pictures not uploaded are still there
    expect(len(picture_items(app)) >= ctx.n_pictures - 1, "Pictures lost after cancelling")


@step
def preferences():
    """Change some preferences and check they are saved"""
    app = ctx.app
    choose_menu_item(app, "Preferences…")
    dialog = wait_window(app, "Preferences")
    screenshot("12-preferences")
    activate(find(dialog, name="Public", pred=lambda a: "radio" in a.get_role_name()))
    activate(find(dialog, name="Screenshot", pred=lambda a: "radio" in a.get_role_name()))
    tab = find(dialog, role="page tab", name="Connection")
    activate(tab) if action_names(tab) else click(app, tab)
    proxy = find(dialog, name="Enable HTTP Proxy", pred=lambda a: "check" in a.get_role_name())
    activate(proxy)
    host = labelled(dialog, "Host:")
    set_text(app, host, "proxy.example.com")
    activate(proxy)
    tab = find(dialog, role="page tab", name="Misc")
    activate(tab) if action_names(tab) else click(app, tab)
    dark = find(dialog, name="Use Dark GTK Theme", pred=lambda a: "check" in a.get_role_name())
    activate(dark)
    screenshot("13-preferences-dark")
    activate(dark)
    activate(button(dialog, "Close"))
    wait_window_gone(app, "Preferences")
    settings = ET.parse(os.path.join(CONFIG_DIR, "settings.xml")).getroot()
    expect(settings.findtext(".//default-visibility/public") == "1",
           "Visibility not saved: %s" % ET.tostring(settings))
    expect(settings.findtext(".//http-proxy/proxy-host") == "proxy.example.com",
           "Proxy not saved: %s" % ET.tostring(settings))


@step
def about_and_help():
    """The about dialog and the help"""
    app = ctx.app
    choose_menu_item(app, "About frogr")
    dialog = wait_window(app, re.compile("About"))
    screenshot("14-about")
    key(app, "Escape", dialog)
    wait_window_gone(app, re.compile("About"))
    choose_menu_item(app, "Help")
    wait_until(lambda: "help:frogr" in opened_uris(), what="the help to be opened")


@step
def drop_files():
    """Drag and drop files from another application"""
    app = ctx.app
    source = subprocess.Popen([sys.executable, "-I", os.path.join(TESTS_DIR, "drag-source.py"),
                               "1000", "100", media("pond.png")],
                              stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        wait_until(lambda: run("xdotool", "search", "--onlyvisible", "--name", "^Drag Source$",
                               check=False).strip(), what="the drag source window")
        pump(0.5)
        geometry = run("xdotool", "getwindowgeometry",
                       run("xdotool", "search", "--onlyvisible", "--name", "^Drag Source$").split()[0])
        sx, sy = map(int, re.search(r"Position: (-?\d+),(-?\d+)", geometry).groups())
        tx, ty = _screen_position(app, picture_view(app))
        n_pictures = len(picture_items(app))
        for attempt in range(3):
            run("xdotool", "mousemove", str(sx + 60), str(sy + 60), "mousedown", "1")
            # Move in small steps, so that the drag starts and the target notices
            for i in range(1, 21):
                run("xdotool", "mousemove", str(sx + 60 + (tx - sx - 60) * i // 20),
                    str(sy + 60 + (ty - sy - 60) * i // 20))
                pump(0.05)
            pump(0.5)
            run("xdotool", "mouseup", "1")
            try:
                wait_until(lambda: len(picture_items(app)) == n_pictures + 1, timeout=5,
                           what="the dropped picture to be loaded")
                break
            except TestFailure:
                if attempt == 2:
                    raise
        screenshot("15-dropped")
    finally:
        source.terminate()
        source.wait()
    # Remove it with the context menu (GTK 3 does not get keyboard
    # events after a drop when there is no window manager around)
    click(app, picture_items(app)[-1], button=3)
    activate(menu_item(app, "Remove Elements"))
    wait_n_pictures(app, n_pictures)


@step
def quit_application():
    """Quit by closing the main window, with some pictures selected"""
    app = ctx.app
    items = picture_items(app)
    expect(items, "There should be pictures to select before quitting")
    view = picture_view(app)
    click_until(app, items[0], lambda: view.get_n_selected_children() > 0, "a selected picture")
    close_main_window(app)
    app.quit()


# Reduced scenario for Wayland, only using AT-SPI (no synthesized input) --

WAYLAND_STEPS = []


def wayland_step(func):
    WAYLAND_STEPS.append(func)
    return func


@wayland_step
def wayland_authorize():
    """Wayland: authorize an account, with pictures passed on startup"""
    ctx.app = app = Frogr(media("frog-c.jpg"), media("tadpole.ogv"))
    alert = wait_alert(app, re.compile("Please press the button to authorize"))
    activate(button(alert, "OK"))
    dialog = wait_window(app, "Authorize frogr", role="dialog")
    entries = find_all(dialog, pred=lambda a: a.get_role_name() in ("text", "entry"))
    for entry, code in zip(entries, ["123", "456", "789"]):
        Atspi.EditableText.set_text_contents(entry, code)
    activate(button(dialog, "Close"))
    wait_until(lambda: "Connected as frogrtester" in status_text(app), what="the account to be connected")
    wait_n_pictures(app, 2)


def activate_menu_item(app, *path):
    """Like choose_menu_item(), but only using AT-SPI actions"""
    menu_button = find(app.window, name=re.compile("^(Main )?Menu$"), role="toggle button")
    activate(menu_button)
    for label in path:
        activate(menu_item(app, label))
    # Menus stay open after toggling check and radio items
    if menu_item(app, path[-1], timeout=0):
        activate(menu_button)
        wait_until(lambda: not menu_item(app, path[-1], timeout=0), what="the menu to close")


@wayland_step
def wayland_menus_and_dialogs():
    """Wayland: the main menu, preferences, about and the file chooser"""
    app = ctx.app
    activate_menu_item(app, "Preferences…")
    dialog = wait_window(app, "Preferences")
    activate(button(dialog, "Cancel"))
    wait_window_gone(app, "Preferences")

    activate_menu_item(app, "Sort Elements", "By Title")

    activate_menu_item(app, "About frogr")
    dialog = wait_window(app, re.compile("About"))
    activate(button(dialog, "Close"))
    wait_window_gone(app, re.compile("About"))

    activate(button(app.window, "Add"))
    chooser = wait_window(app, "Select a Picture")
    activate(button(chooser, "Cancel"))
    wait_window_gone(app, "Select a Picture")


@wayland_step
def wayland_quit():
    """Wayland: quit by closing the main window"""
    app = ctx.app
    activate(button(app.window, "Close"))
    app.quit()


def main():
    create_media()
    failed = None
    steps = WAYLAND_STEPS if os.environ.get("FROGR_TEST_WAYLAND") else STEPS
    for func in steps:
        if failed:
            log("SKIP  %s" % func.__name__)
            continue
        start = time.monotonic()
        try:
            func()
            if ctx.app and ctx.app.alive():
                pump(0.3)
                ctx.app.check_health()
            log("PASS  %s (%.1fs)" % (func.__name__, time.monotonic() - start))
        except Exception as e:
            failed = func.__name__
            log("FAIL  %s: %s" % (func.__name__, e))
            if not isinstance(e, TestFailure):
                traceback.print_exc()
            log("      screenshot: %s" % screenshot("FAILED-" + func.__name__))
            if ctx.app and ctx.app.alive():
                dump_tree(ctx.app, os.path.join(W, "FAILED-tree.txt"))
                log("      a11y tree: %s" % os.path.join(W, "FAILED-tree.txt"))
            log("      frogr log: %s" % os.path.join(W, "frogr.log"))
            # Handy to investigate failures: run some code in the session
            if os.environ.get("FROGR_TEST_ON_FAILURE"):
                exec(open(os.environ["FROGR_TEST_ON_FAILURE"]).read(), globals())
    if ctx.app:
        ctx.app.kill()
    log("\n%s (work dir: %s)" % ("FAILED" if failed else "ALL PASSED", W))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
