/*
 * frogr-gtk-compat.h -- Helpers to build frogr with different GTK versions
 *
 * Copyright (C) 2026 Mario Sanchez Prada
 * Authors: Mario Sanchez Prada <msanchez@gnome.org>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of version 3 of the GNU General Public
 * License as published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see <http://www.gnu.org/licenses/>
 *
 */

/*
 * This is the only place, together with the GTK specific implementations
 * of some widgets under src/gtk3 and src/gtk4, where code depending on
 * the GTK version being used is allowed. Everything else should be
 * written in terms of the API common to all the supported versions, and
 * the helpers defined here for those cases where the API is different
 * but equivalent.
 */

#ifndef FROGR_GTK_COMPAT_H
#define FROGR_GTK_COMPAT_H

#include <gtk/gtk.h>

G_BEGIN_DECLS

/* Base type for composite widgets wrapping a single child (macros, and
   not typedefs, so that G_DECLARE_*_TYPE can find the autoptr functions) */
#define FrogrBin GtkBin
#define FrogrBinClass GtkBinClass
#define FROGR_TYPE_BIN GTK_TYPE_BIN

/* Called when the user asks to close a window: return TRUE to keep it */
typedef gboolean (*FrogrCloseRequestFunc) (GtkWindow *window, gpointer data);

/* Called when a keyboard shortcut is pressed */
typedef void (*FrogrShortcutFunc) (GtkWidget *widget, gpointer data);

/* Containers: children added through these are always visible, like
   in GTK 4, so there is no need to show them explicitly with GTK 3 */
void frogr_box_append (GtkBox *box, GtkWidget *child);

void frogr_window_set_child (GtkWindow *window, GtkWidget *child);

/* Widgets */
void frogr_widget_add_css_class (GtkWidget *widget, const gchar *css_class);

void frogr_widget_class_set_dialog_role (GtkWidgetClass *widget_class);

/* Windows */
GtkWidget *frogr_header_bar_new_for_window (GtkWindow *window, gboolean show_window_buttons);

void frogr_window_set_default_widget (GtkWindow *window, GtkWidget *widget);

/* Hints for the window manager about a window being a dialog */
void frogr_window_set_dialog_hints (GtkWindow *window);

void frogr_window_connect_close_request (GtkWindow *window, FrogrCloseRequestFunc func, gpointer data);

void frogr_window_add_shortcut (GtkWindow *window, guint keyval, FrogrShortcutFunc func, gpointer data);

G_END_DECLS

#endif /* FROGR_GTK_COMPAT_H */
