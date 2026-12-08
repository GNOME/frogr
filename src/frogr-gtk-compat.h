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
#if GTK_CHECK_VERSION (4, 0, 0)
#define FrogrBin GtkWidget
#define FrogrBinClass GtkWidgetClass
#define FROGR_TYPE_BIN GTK_TYPE_WIDGET
#else
#define FrogrBin GtkBin
#define FrogrBinClass GtkBinClass
#define FROGR_TYPE_BIN GTK_TYPE_BIN
#endif

/* Called when the user asks to close a window: return TRUE to keep it */
typedef gboolean (*FrogrCloseRequestFunc) (GtkWindow *window, gpointer data);

/* Called when a keyboard shortcut is pressed */
typedef void (*FrogrShortcutFunc) (GtkWidget *widget, gpointer data);

/* Containers: children added through these are always visible, like
   in GTK 4, so there is no need to show them explicitly with GTK 3 */
void frogr_box_append (GtkBox *box, GtkWidget *child);

void frogr_box_pack_start (GtkBox *box, GtkWidget *child, gboolean expand, gboolean fill, guint padding);

void frogr_grid_attach (GtkGrid *grid, GtkWidget *child, gint left, gint top, gint width, gint height);

void frogr_notebook_append_page (GtkNotebook *notebook, GtkWidget *child, GtkWidget *tab_label);

void frogr_header_bar_pack_start (GtkHeaderBar *header_bar, GtkWidget *child);

void frogr_header_bar_pack_end (GtkHeaderBar *header_bar, GtkWidget *child);

void frogr_header_bar_set_title_widget (GtkHeaderBar *header_bar, GtkWidget *title_widget);

void frogr_window_set_child (GtkWindow *window, GtkWidget *child);

void frogr_button_set_child (GtkButton *button, GtkWidget *child);

GtkWidget *frogr_scrolled_window_new (GtkWidget *child, gboolean has_frame);

/* Widgets */
void frogr_widget_add_css_class (GtkWidget *widget, const gchar *css_class);

void frogr_widget_class_set_dialog_role (GtkWidgetClass *widget_class);

GtkWidget *frogr_image_new_from_icon_name (const gchar *icon_name);

GtkWidget *frogr_button_new_from_icon_name (const gchar *icon_name);

GtkWidget *frogr_button_new_with_icon_and_label (const gchar *icon_name, const gchar *label);

void frogr_button_set_flat (GtkButton *button);

void frogr_menu_button_set_icon_name (GtkMenuButton *menu_button, const gchar *icon_name);

void frogr_image_set_from_pixbuf (GtkImage *image, GdkPixbuf *pixbuf);

void frogr_label_set_wrap (GtkLabel *label, gboolean wrap);

/* Check and radio buttons (toggle buttons in GTK 3, but not in GTK 4) */
GtkWidget *frogr_radio_button_new_with_mnemonic (GtkWidget *group_member, const gchar *mnemonic);

GSList *frogr_radio_button_get_group (GtkWidget *radio_button);

gboolean frogr_check_button_get_active (GtkWidget *button);

void frogr_check_button_set_active (GtkWidget *button, gboolean active);

gboolean frogr_check_button_get_inconsistent (GtkWidget *button);

void frogr_check_button_set_inconsistent (GtkWidget *button, gboolean inconsistent);

/* Combo boxes with a list of strings (GtkComboBoxText in GTK 3,
   deprecated in GTK 4, where GtkDropDown is used instead) */
typedef void (*FrogrComboChangedFunc) (GtkWidget *combo, gpointer data);

GtkWidget *frogr_combo_new_with_strings (const gchar * const *strings);

gint frogr_combo_get_active (GtkWidget *combo);

void frogr_combo_set_active (GtkWidget *combo, gint index);

void frogr_combo_connect_changed (GtkWidget *combo, FrogrComboChangedFunc func, gpointer data);

/* Entries */
const gchar *frogr_entry_get_text (GtkWidget *entry);

void frogr_entry_set_text (GtkWidget *entry, const gchar *text);

void frogr_entry_set_width_chars (GtkWidget *entry, gint n_chars);

void frogr_entry_connect_insert_text (GtkWidget *entry, GCallback callback, gpointer data);

/* Icons */
void frogr_icon_theme_add_search_path (const gchar *path);

/* Windows */
void frogr_window_destroy (GtkWindow *window);

GtkWidget *frogr_header_bar_new_for_window (GtkWindow *window, gboolean show_window_buttons);

void frogr_window_set_default_widget (GtkWindow *window, GtkWidget *widget);

/* Hints for the window manager about a window being a dialog */
void frogr_window_set_dialog_hints (GtkWindow *window);

void frogr_window_connect_close_request (GtkWindow *window, FrogrCloseRequestFunc func, gpointer data);

void frogr_window_add_shortcut (GtkWindow *window, guint keyval, FrogrShortcutFunc func, gpointer data);

/* Settings */
void frogr_settings_set_prefer_dark_theme (gboolean value);

G_END_DECLS

#endif /* FROGR_GTK_COMPAT_H */
