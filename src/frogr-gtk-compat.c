/*
 * frogr-gtk-compat.c -- Helpers to build frogr with different GTK versions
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

#include "frogr-gtk-compat.h"

typedef struct {
  GCallback func;
  gpointer data;
  guint keyval;
} CallbackData;

static CallbackData *
_callback_data_new (GCallback func, gpointer data)
{
  CallbackData *callback_data = g_new0 (CallbackData, 1);
  callback_data->func = func;
  callback_data->data = data;
  return callback_data;
}

static void
_callback_data_free (gpointer data, GClosure *closure)
{
  g_free (data);
}


static void
_combo_box_changed_cb (GtkComboBox *combo_box, gpointer data)
{
  CallbackData *callback_data = data;
  ((FrogrComboChangedFunc) callback_data->func) (GTK_WIDGET (combo_box), callback_data->data);
}

static void
_sync_header_bar_title_cb (GtkWindow *window, GParamSpec *pspec, gpointer data)
{
  gtk_header_bar_set_title (GTK_HEADER_BAR (data), gtk_window_get_title (window));
}

static gboolean
_delete_event_cb (GtkWidget *widget, GdkEvent *event, gpointer data)
{
  CallbackData *callback_data = data;
  return ((FrogrCloseRequestFunc) callback_data->func) (GTK_WINDOW (widget), callback_data->data);
}

static gboolean
_key_press_event_cb (GtkWidget *widget, GdkEventKey *event, gpointer data)
{
  CallbackData *callback_data = data;

  if (event->keyval != callback_data->keyval
      || (event->state & gtk_accelerator_get_default_mod_mask ()))
    return FALSE;

  ((FrogrShortcutFunc) callback_data->func) (widget, callback_data->data);
  return TRUE;
}


/* Containers */

void
frogr_box_append (GtkBox *box, GtkWidget *child)
{
  gtk_box_pack_start (box, child, FALSE, TRUE, 0);
  gtk_widget_show (child);
}

void
frogr_box_pack_start (GtkBox *box, GtkWidget *child, gboolean expand, gboolean fill, guint padding)
{
  gtk_box_pack_start (box, child, expand, fill, padding);
  gtk_widget_show (child);
}

void
frogr_grid_attach (GtkGrid *grid, GtkWidget *child, gint left, gint top, gint width, gint height)
{
  gtk_grid_attach (grid, child, left, top, width, height);
  gtk_widget_show (child);
}

void
frogr_notebook_append_page (GtkNotebook *notebook, GtkWidget *child, GtkWidget *tab_label)
{
  gtk_notebook_append_page (notebook, child, tab_label);
  gtk_widget_show (child);
  gtk_widget_show (tab_label);
}

void
frogr_header_bar_pack_start (GtkHeaderBar *header_bar, GtkWidget *child)
{
  gtk_header_bar_pack_start (header_bar, child);
  gtk_widget_show (child);
}

void
frogr_header_bar_pack_end (GtkHeaderBar *header_bar, GtkWidget *child)
{
  gtk_header_bar_pack_end (header_bar, child);
  gtk_widget_show (child);
}

void
frogr_header_bar_set_title_widget (GtkHeaderBar *header_bar, GtkWidget *title_widget)
{
  gtk_header_bar_set_custom_title (header_bar, title_widget);
  gtk_widget_show (title_widget);
}

void
frogr_window_set_child (GtkWindow *window, GtkWidget *child)
{
  gtk_container_add (GTK_CONTAINER (window), child);
  gtk_widget_show (child);
}

void
frogr_button_set_child (GtkButton *button, GtkWidget *child)
{
  GtkWidget *old_child = gtk_bin_get_child (GTK_BIN (button));

  if (old_child == child)
    return;

  if (old_child)
    gtk_container_remove (GTK_CONTAINER (button), old_child);

  gtk_container_add (GTK_CONTAINER (button), child);
  gtk_widget_show (child);
}

GtkWidget *
frogr_scrolled_window_new (GtkWidget *child, gboolean has_frame)
{
  GtkWidget *scrolled_window = NULL;

  scrolled_window = gtk_scrolled_window_new (NULL, NULL);
  if (has_frame)
    gtk_scrolled_window_set_shadow_type (GTK_SCROLLED_WINDOW (scrolled_window), GTK_SHADOW_ETCHED_IN);

  if (child)
    {
      gtk_container_add (GTK_CONTAINER (scrolled_window), child);
      gtk_widget_show (child);
    }

  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled_window),
                                  GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
  return scrolled_window;
}


/* Widgets */

void
frogr_widget_add_css_class (GtkWidget *widget, const gchar *css_class)
{
  gtk_style_context_add_class (gtk_widget_get_style_context (widget), css_class);
}

void
frogr_widget_class_set_dialog_role (GtkWidgetClass *widget_class)
{
  gtk_widget_class_set_accessible_role (widget_class, ATK_ROLE_DIALOG);
}

GtkWidget *
frogr_image_new_from_icon_name (const gchar *icon_name)
{
  return gtk_image_new_from_icon_name (icon_name, GTK_ICON_SIZE_BUTTON);
}

GtkWidget *
frogr_button_new_from_icon_name (const gchar *icon_name)
{
  return gtk_button_new_from_icon_name (icon_name, GTK_ICON_SIZE_BUTTON);
}

GtkWidget *
frogr_button_new_with_icon_and_label (const gchar *icon_name, const gchar *label)
{
  GtkWidget *button = NULL;

  button = gtk_button_new_with_label (label);
  gtk_button_set_image (GTK_BUTTON (button), gtk_image_new_from_icon_name (icon_name, GTK_ICON_SIZE_BUTTON));
  gtk_button_set_always_show_image (GTK_BUTTON (button), TRUE);

  return button;
}

void
frogr_button_set_flat (GtkButton *button)
{
  gtk_button_set_relief (button, GTK_RELIEF_NONE);
}

void
frogr_menu_button_set_icon_name (GtkMenuButton *menu_button, const gchar *icon_name)
{
  gtk_button_set_image (GTK_BUTTON (menu_button),
                        gtk_image_new_from_icon_name (icon_name, GTK_ICON_SIZE_BUTTON));
}

void
frogr_image_set_from_pixbuf (GtkImage *image, GdkPixbuf *pixbuf)
{
  gtk_image_set_from_pixbuf (image, pixbuf);
}

void
frogr_label_set_wrap (GtkLabel *label, gboolean wrap)
{
  gtk_label_set_line_wrap (label, wrap);
}


/* Check and radio buttons */

GtkWidget *
frogr_radio_button_new_with_mnemonic (GtkWidget *group_member, const gchar *mnemonic)
{
  return gtk_radio_button_new_with_mnemonic_from_widget (group_member ? GTK_RADIO_BUTTON (group_member) : NULL,
                                                         mnemonic);
}

GSList *
frogr_radio_button_get_group (GtkWidget *radio_button)
{
  return gtk_radio_button_get_group (GTK_RADIO_BUTTON (radio_button));
}

gboolean
frogr_check_button_get_active (GtkWidget *button)
{
  return gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (button));
}

void
frogr_check_button_set_active (GtkWidget *button, gboolean active)
{
  gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (button), active);
}

gboolean
frogr_check_button_get_inconsistent (GtkWidget *button)
{
  return gtk_toggle_button_get_inconsistent (GTK_TOGGLE_BUTTON (button));
}

void
frogr_check_button_set_inconsistent (GtkWidget *button, gboolean inconsistent)
{
  gtk_toggle_button_set_inconsistent (GTK_TOGGLE_BUTTON (button), inconsistent);
}


/* Combo boxes */

GtkWidget *
frogr_combo_new_with_strings (const gchar * const *strings)
{
  GtkWidget *combo = gtk_combo_box_text_new ();
  gint i;

  for (i = 0; strings[i]; i++)
    gtk_combo_box_text_append_text (GTK_COMBO_BOX_TEXT (combo), strings[i]);

  return combo;
}

gint
frogr_combo_get_active (GtkWidget *combo)
{
  return gtk_combo_box_get_active (GTK_COMBO_BOX (combo));
}

void
frogr_combo_set_active (GtkWidget *combo, gint index)
{
  gtk_combo_box_set_active (GTK_COMBO_BOX (combo), index);
}

void
frogr_combo_connect_changed (GtkWidget *combo, FrogrComboChangedFunc func, gpointer data)
{
  g_signal_connect_data (combo, "changed",
                         G_CALLBACK (_combo_box_changed_cb),
                         _callback_data_new (G_CALLBACK (func), data),
                         _callback_data_free, 0);
}


/* Entries */

const gchar *
frogr_entry_get_text (GtkWidget *entry)
{
  return gtk_entry_get_text (GTK_ENTRY (entry));
}

void
frogr_entry_set_text (GtkWidget *entry, const gchar *text)
{
  gtk_entry_set_text (GTK_ENTRY (entry), text);
}

void
frogr_entry_set_width_chars (GtkWidget *entry, gint n_chars)
{
  gtk_entry_set_width_chars (GTK_ENTRY (entry), n_chars);
}

void
frogr_entry_connect_insert_text (GtkWidget *entry, GCallback callback, gpointer data)
{
  g_signal_connect (entry, "insert-text", callback, data);
}


/* Icons */

void
frogr_icon_theme_add_search_path (const gchar *path)
{
  gtk_icon_theme_append_search_path (gtk_icon_theme_get_default (), path);
}


/* Windows */

void
frogr_window_destroy (GtkWindow *window)
{
  gtk_widget_destroy (GTK_WIDGET (window));
}

GtkWidget *
frogr_header_bar_new_for_window (GtkWindow *window, gboolean show_window_buttons)
{
  GtkWidget *header_bar = gtk_header_bar_new ();

  gtk_header_bar_set_show_close_button (GTK_HEADER_BAR (header_bar), show_window_buttons);
  gtk_window_set_titlebar (window, header_bar);
  gtk_widget_show (header_bar);

  /* Header bars do not show the title of the window by themselves */
  _sync_header_bar_title_cb (window, NULL, header_bar);
  g_signal_connect_object (window, "notify::title",
                           G_CALLBACK (_sync_header_bar_title_cb),
                           header_bar, 0);

  return header_bar;
}

void
frogr_window_set_default_widget (GtkWindow *window, GtkWidget *widget)
{
  gtk_widget_set_can_default (widget, TRUE);
  gtk_window_set_default (window, widget);
}

void
frogr_window_set_dialog_hints (GtkWindow *window)
{
  /* GTK 4 lets the compositor decide, based on being modal and transient */
  gtk_window_set_type_hint (window, GDK_WINDOW_TYPE_HINT_DIALOG);
  gtk_window_set_position (window, GTK_WIN_POS_CENTER_ON_PARENT);
}

void
frogr_window_connect_close_request (GtkWindow *window, FrogrCloseRequestFunc func, gpointer data)
{
  g_signal_connect_data (window, "delete-event",
                         G_CALLBACK (_delete_event_cb),
                         _callback_data_new (G_CALLBACK (func), data),
                         _callback_data_free, 0);
}

void
frogr_window_add_shortcut (GtkWindow *window, guint keyval, FrogrShortcutFunc func, gpointer data)
{
  CallbackData *callback_data = _callback_data_new (G_CALLBACK (func), data);

  callback_data->keyval = keyval;
  g_signal_connect_data (window, "key-press-event",
                         G_CALLBACK (_key_press_event_cb),
                         callback_data,
                         _callback_data_free, 0);
}
