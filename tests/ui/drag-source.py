#!/usr/bin/env python3
#
# drag-source.py -- A window to drag files from, for frogr's UI tests
#
# Copyright (C) 2026 Mario Sanchez Prada
#
# This program is free software; you can redistribute it and/or
# modify it under the terms of version 3 of the GNU General Public
# License as published by the Free Software Foundation.
#
# Usage: drag-source.py <x> <y> <file>...
#
# Shows a small window at the given position, which offers the URIs of
# the files passed when dragging from any point inside it.

import sys

import gi
gi.require_version("Gdk", "3.0")
gi.require_version("Gtk", "3.0")
from gi.repository import Gdk, Gio, Gtk  # noqa: E402

x, y = int(sys.argv[1]), int(sys.argv[2])
uris = [Gio.File.new_for_path(path).get_uri() for path in sys.argv[3:]]


def on_drag_data_get(widget, context, data, info, time):
    data.set_uris(uris)


window = Gtk.Window(title="Drag Source")
window.set_default_size(120, 120)
window.move(x, y)
area = Gtk.EventBox()
area.add(Gtk.Label(label="Drag me"))
area.drag_source_set(Gdk.ModifierType.BUTTON1_MASK, [], Gdk.DragAction.COPY)
area.drag_source_add_uri_targets()
area.connect("drag-data-get", on_drag_data_get)
window.add(area)
window.connect("destroy", Gtk.main_quit)
window.show_all()
Gtk.main()
