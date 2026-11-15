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
frogr_window_set_child (GtkWindow *window, GtkWidget *child)
{
  gtk_container_add (GTK_CONTAINER (window), child);
  gtk_widget_show (child);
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


/* Windows */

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
