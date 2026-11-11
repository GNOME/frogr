/*
 * frogr-dialogs.h -- Message dialogs and file choosers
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
 * Simple dialogs provided by GTK, which are very different between GTK
 * versions, so there is one implementation of this API for each one.
 *
 * All the dialogs are modal and asynchronous. Callbacks for the file
 * choosers are only called if the user actually chose something.
 */

#ifndef FROGR_DIALOGS_H
#define FROGR_DIALOGS_H

#include <gtk/gtk.h>

G_BEGIN_DECLS

typedef enum {
  FROGR_MESSAGE_INFO,
  FROGR_MESSAGE_WARNING,
  FROGR_MESSAGE_ERROR
} FrogrMessageType;

/* Called when the message dialog is dismissed with its button (and not
   when closed in any other way, like pressing Escape) */
typedef void (*FrogrMessageCallback) (gpointer data);

/* Called with the URIs of the files chosen (the callback owns the list) */
typedef void (*FrogrFilesCallback) (GSList *uris, gpointer data);

/* Called with the local path of the file chosen */
typedef void (*FrogrFileCallback) (const gchar *path, gpointer data);

/* The label for "OK" buttons, translated by GTK itself */
const gchar *frogr_dialogs_get_ok_label (void);

/* A NULL button label means "Close" */
void frogr_dialogs_show_message (GtkWindow *parent,
                                 FrogrMessageType type,
                                 const gchar *message,
                                 const gchar *button_label,
                                 FrogrMessageCallback callback,
                                 gpointer data);

/* Asks the user to confirm something, with a "Cancel" button and another
   one with the given label. The callback is only called if the user
   chooses the latter */
void frogr_dialogs_confirm (GtkWindow *parent,
                            const gchar *message,
                            const gchar *accept_label,
                            FrogrMessageCallback callback,
                            gpointer data);

void frogr_dialogs_choose_pictures (GtkWindow *parent,
                                    FrogrFilesCallback callback,
                                    gpointer data);

void frogr_dialogs_choose_project_to_open (GtkWindow *parent,
                                           FrogrFileCallback callback,
                                           gpointer data);

void frogr_dialogs_choose_project_to_save (GtkWindow *parent,
                                           FrogrFileCallback callback,
                                           gpointer data);

G_END_DECLS  /* FROGR_DIALOGS_H */

#endif
