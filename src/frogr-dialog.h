/*
 * frogr-dialog.h -- Base class for frogr's dialogs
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
 * A window with a content area and some buttons that emit the "response"
 * signal when clicked, like GtkDialog (deprecated in GTK 4), which this
 * replaces with the subset of its API used in frogr.
 *
 * Buttons are placed in a header bar if the "use-header-bar" property is
 * set, or at the bottom otherwise. Closing the dialog, or pressing the
 * Escape key, emits "response" with FROGR_RESPONSE_DELETE_EVENT, but it
 * is up to the handler to actually hide or destroy the dialog.
 */

#ifndef FROGR_DIALOG_H
#define FROGR_DIALOG_H

#include <gtk/gtk.h>

G_BEGIN_DECLS

#define FROGR_TYPE_DIALOG (frogr_dialog_get_type())

G_DECLARE_DERIVABLE_TYPE (FrogrDialog, frogr_dialog, FROGR, DIALOG, GtkWindow)

struct _FrogrDialogClass
{
  GtkWindowClass parent_class;
};

typedef enum {
  FROGR_RESPONSE_NONE,
  FROGR_RESPONSE_ACCEPT,
  FROGR_RESPONSE_CANCEL,
  FROGR_RESPONSE_CLOSE,
  FROGR_RESPONSE_DELETE_EVENT
} FrogrResponseType;

GtkWidget *frogr_dialog_new (GtkWindow *parent, const gchar *title);

GtkWidget *frogr_dialog_get_content_area (FrogrDialog *self);

GtkWidget *frogr_dialog_add_button (FrogrDialog *self, const gchar *mnemonic, FrogrResponseType response);

void frogr_dialog_set_default_response (FrogrDialog *self, FrogrResponseType response);

void frogr_dialog_set_response_sensitive (FrogrDialog *self, FrogrResponseType response, gboolean sensitive);

void frogr_dialog_response (FrogrDialog *self, FrogrResponseType response);

G_END_DECLS  /* FROGR_DIALOG_H */

#endif
