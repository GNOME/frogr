/*
 * frogr-dialogs.c -- Message dialogs and file choosers (GTK 3)
 *
 * Copyright (C) 2009-2026 Mario Sanchez Prada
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
_message_dialog_response_cb (GtkDialog *dialog, gint response, gpointer data)
{
  g_autofree DialogData *dialog_data = data;

  gtk_widget_destroy (GTK_WIDGET (dialog));

  if (response == GTK_RESPONSE_ACCEPT && dialog_data->callback)
    ((FrogrMessageCallback) dialog_data->callback) (dialog_data->data);
}

static GtkWidget *
_file_chooser_new (GtkWindow *parent, const gchar *title,
                   GtkFileChooserAction action, const gchar *accept_label)
{
  GtkWidget *dialog = NULL;

  dialog = gtk_file_chooser_dialog_new (title, parent, action,
                                        _("_Cancel"), GTK_RESPONSE_CANCEL,
                                        accept_label, GTK_RESPONSE_ACCEPT,
                                        NULL);

  gtk_dialog_set_default_response (GTK_DIALOG (dialog), GTK_RESPONSE_ACCEPT);
  gtk_window_set_modal (GTK_WINDOW (dialog), TRUE);

  return dialog;
}

static void
_choose_pictures_response_cb (GtkDialog *dialog, gint response, gpointer data)
{
  g_autofree DialogData *dialog_data = data;

  if (response == GTK_RESPONSE_ACCEPT)
    {
      GSList *fileuris = NULL;

      fileuris = gtk_file_chooser_get_uris (GTK_FILE_CHOOSER (dialog));
      if (fileuris != NULL)
        ((FrogrFilesCallback) dialog_data->callback) (fileuris, dialog_data->data);
    }

  gtk_widget_destroy (GTK_WIDGET (dialog));
}

static void
_choose_project_response_cb (GtkDialog *dialog, gint response, gpointer data)
{
  g_autofree DialogData *dialog_data = data;

  if (response == GTK_RESPONSE_ACCEPT)
    {
      g_autofree gchar *filename = NULL;

      filename = gtk_file_chooser_get_filename (GTK_FILE_CHOOSER (dialog));
      if (filename != NULL)
        ((FrogrFileCallback) dialog_data->callback) (filename, dialog_data->data);
    }

  gtk_widget_destroy (GTK_WIDGET (dialog));
}


/* Public API */

const gchar *
frogr_dialogs_get_ok_label (void)
{
  /* GTK translates this already, in all the languages it supports */
  return g_dgettext ("gtk30", "_OK");
}

void
frogr_dialogs_show_message (GtkWindow *parent,
                            FrogrMessageType type,
                            const gchar *message,
                            const gchar *button_label,
                            FrogrMessageCallback callback,
                            gpointer data)
{
  GtkWidget *dialog = NULL;
  GtkMessageType message_type = GTK_MESSAGE_INFO;

  if (type == FROGR_MESSAGE_WARNING)
    message_type = GTK_MESSAGE_WARNING;
  else if (type == FROGR_MESSAGE_ERROR)
    message_type = GTK_MESSAGE_ERROR;

  dialog = gtk_message_dialog_new (parent,
                                   GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                   message_type,
                                   GTK_BUTTONS_NONE,
                                   "%s", message);
  gtk_window_set_title (GTK_WINDOW (dialog), APP_SHORTNAME);
  gtk_dialog_add_button (GTK_DIALOG (dialog),
                         button_label ? button_label : _("_Close"),
                         GTK_RESPONSE_ACCEPT);

  g_signal_connect (G_OBJECT (dialog), "response",
                    G_CALLBACK (_message_dialog_response_cb),
                    _dialog_data_new (G_CALLBACK (callback), data));

  gtk_widget_show (dialog);
}

void
frogr_dialogs_confirm (GtkWindow *parent,
                       const gchar *message,
                       const gchar *accept_label,
                       FrogrMessageCallback callback,
                       gpointer data)
{
  GtkWidget *dialog = NULL;

  dialog = gtk_message_dialog_new (parent,
                                   GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                   GTK_MESSAGE_QUESTION,
                                   GTK_BUTTONS_NONE,
                                   "%s", message);
  gtk_window_set_title (GTK_WINDOW (dialog), APP_SHORTNAME);
  gtk_dialog_add_buttons (GTK_DIALOG (dialog),
                          _("_Cancel"), GTK_RESPONSE_CANCEL,
                          accept_label, GTK_RESPONSE_ACCEPT,
                          NULL);
  gtk_dialog_set_default_response (GTK_DIALOG (dialog), GTK_RESPONSE_CANCEL);

  g_signal_connect (G_OBJECT (dialog), "response",
                    G_CALLBACK (_message_dialog_response_cb),
                    _dialog_data_new (G_CALLBACK (callback), data));

  gtk_widget_show (dialog);
}

void
frogr_dialogs_choose_pictures (GtkWindow *parent,
                               FrogrFilesCallback callback,
                               gpointer data)
{
  GtkWidget *dialog;
  GtkFileFilter *all_filter;
  GtkFileFilter *image_filter;
#if HAVE_GSTREAMER
  GtkFileFilter *video_filter;
#endif
  const gchar * const *supported_mimetypes;
  gint i;

  dialog = _file_chooser_new (parent, _("Select a Picture"),
                              GTK_FILE_CHOOSER_ACTION_OPEN, _("_Open"));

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

  gtk_file_filter_set_name (all_filter, _("All Files"));
  gtk_file_chooser_add_filter (GTK_FILE_CHOOSER (dialog), all_filter);

  gtk_file_filter_set_name (image_filter, _("Image Files"));
  gtk_file_chooser_add_filter (GTK_FILE_CHOOSER (dialog), image_filter);

#if HAVE_GSTREAMER
  gtk_file_filter_set_name (video_filter, _("Video Files"));
  gtk_file_chooser_add_filter (GTK_FILE_CHOOSER (dialog), video_filter);
#endif

  gtk_file_chooser_set_select_multiple (GTK_FILE_CHOOSER (dialog), TRUE);
  gtk_file_chooser_set_local_only (GTK_FILE_CHOOSER (dialog), FALSE);

  g_signal_connect (G_OBJECT (dialog), "response",
                    G_CALLBACK (_choose_pictures_response_cb),
                    _dialog_data_new (G_CALLBACK (callback), data));

  gtk_widget_show (dialog);
}

void
frogr_dialogs_choose_project_to_open (GtkWindow *parent,
                                      FrogrFileCallback callback,
                                      gpointer data)
{
  GtkWidget *dialog;
  GtkFileFilter *filter;

  dialog = _file_chooser_new (parent, _("Select File"),
                              GTK_FILE_CHOOSER_ACTION_OPEN, _("_Open"));

  gtk_file_chooser_set_select_multiple (GTK_FILE_CHOOSER (dialog), FALSE);
  gtk_file_chooser_set_local_only (GTK_FILE_CHOOSER (dialog), TRUE);

  /* Let's allow 'Frogr project files' (*.frogr) files only */
  filter = gtk_file_filter_new ();
  gtk_file_filter_add_pattern (filter, "*.[fF][rR][oO][gG][rR]");
  gtk_file_filter_set_name (filter, _("Frogr Project Files"));
  gtk_file_chooser_add_filter (GTK_FILE_CHOOSER (dialog), filter);

  g_signal_connect (G_OBJECT (dialog), "response",
                    G_CALLBACK (_choose_project_response_cb),
                    _dialog_data_new (G_CALLBACK (callback), data));

  gtk_widget_show (dialog);
}

void
frogr_dialogs_choose_project_to_save (GtkWindow *parent,
                                      FrogrFileCallback callback,
                                      gpointer data)
{
  GtkWidget *dialog;

  dialog = _file_chooser_new (parent, _("Select Destination"),
                              GTK_FILE_CHOOSER_ACTION_SAVE, _("_Save"));

  gtk_file_chooser_set_current_name (GTK_FILE_CHOOSER (dialog), _("Untitled Project.frogr"));
  gtk_file_chooser_set_do_overwrite_confirmation (GTK_FILE_CHOOSER (dialog), TRUE);
  gtk_file_chooser_set_select_multiple (GTK_FILE_CHOOSER (dialog), FALSE);
  gtk_file_chooser_set_local_only (GTK_FILE_CHOOSER (dialog), TRUE);

  g_signal_connect (G_OBJECT (dialog), "response",
                    G_CALLBACK (_choose_project_response_cb),
                    _dialog_data_new (G_CALLBACK (callback), data));

  gtk_widget_show (dialog);
}
