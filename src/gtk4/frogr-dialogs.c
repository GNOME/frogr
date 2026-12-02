/*
 * frogr-dialogs.c -- Message dialogs and file choosers (GTK 4)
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

#include "frogr-dialogs.h"

#include "frogr-global-defs.h"
#include "frogr-util.h"

#include <config.h>
#include <glib/gi18n.h>

typedef struct {
  GCallback callback;
  gpointer data;
} DialogData;

static DialogData *
_dialog_data_new (GCallback callback, gpointer data)
{
  DialogData *dialog_data = g_new0 (DialogData, 1);
  dialog_data->callback = callback;
  dialog_data->data = data;
  return dialog_data;
}

static void
_alert_dialog_choose_cb (GObject *source, GAsyncResult *result, gpointer data)
{
  g_autofree DialogData *dialog_data = data;
  gint button;

  /* -1 means that the dialog was cancelled (e.g. pressing Escape) */
  button = gtk_alert_dialog_choose_finish (GTK_ALERT_DIALOG (source), result, NULL);
  if (button == 0 && dialog_data->callback)
    ((FrogrMessageCallback) dialog_data->callback) (dialog_data->data);
}

static void
_confirm_dialog_choose_cb (GObject *source, GAsyncResult *result, gpointer data)
{
  g_autofree DialogData *dialog_data = data;
  gint button;

  /* Only the second button (not "Cancel", nor Escape) confirms */
  button = gtk_alert_dialog_choose_finish (GTK_ALERT_DIALOG (source), result, NULL);
  if (button == 1 && dialog_data->callback)
    ((FrogrMessageCallback) dialog_data->callback) (dialog_data->data);
}

static GtkFileDialog *
_file_dialog_new (const gchar *title, const gchar *accept_label)
{
  GtkFileDialog *dialog = gtk_file_dialog_new ();

  gtk_file_dialog_set_title (dialog, title);
  gtk_file_dialog_set_accept_label (dialog, accept_label);
  gtk_file_dialog_set_modal (dialog, TRUE);

  return dialog;
}

static void
_choose_pictures_cb (GObject *source, GAsyncResult *result, gpointer data)
{
  g_autofree DialogData *dialog_data = data;
  g_autoptr(GListModel) files = NULL;
  GSList *fileuris = NULL;
  guint i;

  files = gtk_file_dialog_open_multiple_finish (GTK_FILE_DIALOG (source), result, NULL);
  if (!files)
    return;

  for (i = 0; i < g_list_model_get_n_items (files); i++)
    {
      g_autoptr(GFile) file = g_list_model_get_item (files, i);
      fileuris = g_slist_append (fileuris, g_file_get_uri (file));
    }

  if (fileuris != NULL)
    ((FrogrFilesCallback) dialog_data->callback) (fileuris, dialog_data->data);
}

static void
_choose_project_to_open_cb (GObject *source, GAsyncResult *result, gpointer data)
{
  g_autofree DialogData *dialog_data = data;
  g_autoptr(GFile) file = NULL;
  g_autofree gchar *path = NULL;

  file = gtk_file_dialog_open_finish (GTK_FILE_DIALOG (source), result, NULL);
  if (file)
    path = g_file_get_path (file);

  if (path)
    ((FrogrFileCallback) dialog_data->callback) (path, dialog_data->data);
}

static void
_choose_project_to_save_cb (GObject *source, GAsyncResult *result, gpointer data)
{
  g_autofree DialogData *dialog_data = data;
  g_autoptr(GFile) file = NULL;
  g_autofree gchar *path = NULL;

  file = gtk_file_dialog_save_finish (GTK_FILE_DIALOG (source), result, NULL);
  if (file)
    path = g_file_get_path (file);

  if (path)
    ((FrogrFileCallback) dialog_data->callback) (path, dialog_data->data);
}


/* Public API */

const gchar *
frogr_dialogs_get_ok_label (void)
{
  /* GTK translates this already, in all the languages it supports */
  return g_dgettext ("gtk40", "_OK");
}

void
frogr_dialogs_show_message (GtkWindow *parent,
                            FrogrMessageType type,
                            const gchar *message,
                            const gchar *button_label,
                            FrogrMessageCallback callback,
                            gpointer data)
{
  g_autoptr(GtkAlertDialog) dialog = NULL;
  g_auto(GStrv) lines = NULL;
  const gchar *buttons[2] = { NULL, NULL };

  /* Most messages have a short summary in the first line, followed by
     some details, which is exactly what alert dialogs are meant for */
  lines = g_strsplit (message, "\n", 2);
  dialog = gtk_alert_dialog_new ("%s", lines[0] ? lines[0] : "");
  if (lines[0] && lines[1] && lines[1][0] != '\0')
    gtk_alert_dialog_set_detail (dialog, lines[1]);

  buttons[0] = button_label ? button_label : _("_Close");
  gtk_alert_dialog_set_buttons (dialog, buttons);
  gtk_alert_dialog_set_default_button (dialog, 0);
  gtk_alert_dialog_set_modal (dialog, TRUE);

  gtk_alert_dialog_choose (dialog, parent, NULL,
                           _alert_dialog_choose_cb,
                           _dialog_data_new (G_CALLBACK (callback), data));
}

void
frogr_dialogs_confirm (GtkWindow *parent,
                       const gchar *message,
                       const gchar *accept_label,
                       FrogrMessageCallback callback,
                       gpointer data)
{
  g_autoptr(GtkAlertDialog) dialog = NULL;
  g_auto(GStrv) lines = NULL;
  const gchar *buttons[3] = { NULL, NULL, NULL };

  lines = g_strsplit (message, "\n", 2);
  dialog = gtk_alert_dialog_new ("%s", lines[0] ? lines[0] : "");
  if (lines[0] && lines[1] && lines[1][0] != '\0')
    gtk_alert_dialog_set_detail (dialog, lines[1]);

  buttons[0] = _("_Cancel");
  buttons[1] = accept_label;
  gtk_alert_dialog_set_buttons (dialog, buttons);
  gtk_alert_dialog_set_cancel_button (dialog, 0);
  gtk_alert_dialog_set_default_button (dialog, 0);
  gtk_alert_dialog_set_modal (dialog, TRUE);

  gtk_alert_dialog_choose (dialog, parent, NULL,
                           _confirm_dialog_choose_cb,
                           _dialog_data_new (G_CALLBACK (callback), data));
}

void
frogr_dialogs_choose_pictures (GtkWindow *parent,
                               FrogrFilesCallback callback,
                               gpointer data)
{
  g_autoptr(GtkFileDialog) dialog = NULL;
  g_autoptr(GListStore) filters = NULL;
  g_autoptr(GtkFileFilter) all_filter = NULL;
  g_autoptr(GtkFileFilter) image_filter = NULL;
#if HAVE_GSTREAMER
  g_autoptr(GtkFileFilter) video_filter = NULL;
#endif
  const gchar * const *supported_mimetypes;
  gint i;

  dialog = _file_dialog_new (_("Select a Picture"), _("_Open"));

  /* Set images filter */
  all_filter = gtk_file_filter_new ();
  image_filter = gtk_file_filter_new ();
#if HAVE_GSTREAMER
  video_filter = gtk_file_filter_new ();
#endif

  supported_mimetypes = frogr_util_get_supported_mimetypes ();
  for (i = 0; supported_mimetypes[i]; i++)
    {
      if (g_str_has_prefix (supported_mimetypes[i], "image"))
        gtk_file_filter_add_mime_type (image_filter, supported_mimetypes[i]);
#if HAVE_GSTREAMER
      else
        gtk_file_filter_add_mime_type (video_filter, supported_mimetypes[i]);
#endif

      gtk_file_filter_add_mime_type (all_filter, supported_mimetypes[i]);
    }

  filters = g_list_store_new (GTK_TYPE_FILE_FILTER);

  gtk_file_filter_set_name (all_filter, _("All Files"));
  g_list_store_append (filters, all_filter);

  gtk_file_filter_set_name (image_filter, _("Image Files"));
  g_list_store_append (filters, image_filter);

#if HAVE_GSTREAMER
  gtk_file_filter_set_name (video_filter, _("Video Files"));
  g_list_store_append (filters, video_filter);
#endif

  gtk_file_dialog_set_filters (dialog, G_LIST_MODEL (filters));
  gtk_file_dialog_set_default_filter (dialog, all_filter);

  gtk_file_dialog_open_multiple (dialog, parent, NULL,
                                 _choose_pictures_cb,
                                 _dialog_data_new (G_CALLBACK (callback), data));
}

void
frogr_dialogs_choose_project_to_open (GtkWindow *parent,
                                      FrogrFileCallback callback,
                                      gpointer data)
{
  g_autoptr(GtkFileDialog) dialog = NULL;
  g_autoptr(GListStore) filters = NULL;
  g_autoptr(GtkFileFilter) filter = NULL;

  dialog = _file_dialog_new (_("Select File"), _("_Open"));

  /* Let's allow 'Frogr project files' (*.frogr) files only */
  filter = gtk_file_filter_new ();
  gtk_file_filter_add_pattern (filter, "*.[fF][rR][oO][gG][rR]");
  gtk_file_filter_set_name (filter, _("Frogr Project Files"));

  filters = g_list_store_new (GTK_TYPE_FILE_FILTER);
  g_list_store_append (filters, filter);
  gtk_file_dialog_set_filters (dialog, G_LIST_MODEL (filters));
  gtk_file_dialog_set_default_filter (dialog, filter);

  gtk_file_dialog_open (dialog, parent, NULL,
                        _choose_project_to_open_cb,
                        _dialog_data_new (G_CALLBACK (callback), data));
}

void
frogr_dialogs_choose_project_to_save (GtkWindow *parent,
                                      FrogrFileCallback callback,
                                      gpointer data)
{
  g_autoptr(GtkFileDialog) dialog = NULL;

  dialog = _file_dialog_new (_("Select Destination"), _("_Save"));
  gtk_file_dialog_set_initial_name (dialog, _("Untitled Project.frogr"));

  gtk_file_dialog_save (dialog, parent, NULL,
                        _choose_project_to_save_cb,
                        _dialog_data_new (G_CALLBACK (callback), data));
}
