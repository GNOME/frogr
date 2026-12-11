/*
 * frogr-add-to-set-dialog.c -- 'Add to set' dialog
 *
 * Copyright (C) 2010-2026 Mario Sanchez Prada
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

#include "frogr-add-to-set-dialog.h"

#include "frogr-check-list.h"
#include "frogr-controller.h"
#include "frogr-gtk-compat.h"
#include "frogr-model.h"
#include "frogr-photoset.h"
#include "frogr-picture.h"

#include <config.h>
#include <glib/gi18n.h>

#define MINIMUM_WINDOW_WIDTH 540
#define MINIMUM_WINDOW_HEIGHT 420


struct _FrogrAddToSetDialog {
  FrogrDialog parent;

  GtkWidget *check_list;

  GSList *pictures;
  GSList *photosets;
};

G_DEFINE_TYPE (FrogrAddToSetDialog, frogr_add_to_set_dialog, FROGR_TYPE_DIALOG)


/* Properties */
enum  {
  PROP_0,
  PROP_PICTURES,
  PROP_PHOTOSETS
};



/* Prototypes */

static void _set_pictures (FrogrAddToSetDialog *self, const GSList *pictures);

static void _set_photosets (FrogrAddToSetDialog *self, const GSList *photosets);

static void _fill_dialog_with_data (FrogrAddToSetDialog *self);

static void _update_pictures (FrogrAddToSetDialog *self);

static void _dialog_response_cb (FrogrDialog *dialog, gint response, gpointer data);

/* Private API */

static void
_set_pictures (FrogrAddToSetDialog *self, const GSList *pictures)
{
  self->pictures = g_slist_copy ((GSList*) pictures);
  g_slist_foreach (self->pictures, (GFunc)g_object_ref, NULL);
}

static void
_set_photosets (FrogrAddToSetDialog *self, const GSList *photosets)
{
  self->photosets = g_slist_copy ((GSList*)photosets);
  g_slist_foreach (self->photosets, (GFunc)g_object_ref, NULL);
}

static void
_fill_dialog_with_data (FrogrAddToSetDialog *self)
{
  GSList *current = NULL;

  /* Show the photosets, checked if all the pictures are in them already */
  for (current = self->photosets; current; current = g_slist_next (current))
    {
      FrogrPhotoSet *set = NULL;
      GSList *p_item = NULL;
      gboolean do_check = TRUE;

      if (!FROGR_IS_PHOTOSET (current->data))
        continue;

      set = FROGR_PHOTOSET (current->data);
      for (p_item = self->pictures; p_item; p_item = g_slist_next (p_item))
        {
          if (!frogr_picture_in_photoset (FROGR_PICTURE (p_item->data), set))
            {
              do_check = FALSE;
              break;
            }
        }

      frogr_check_list_append (FROGR_CHECK_LIST (self->check_list), G_OBJECT (set),
                               frogr_photoset_get_title (set),
                               frogr_photoset_get_n_photos (set),
                               do_check);
    }
}

static void
_update_pictures (FrogrAddToSetDialog *self)
{
  FrogrPicture *picture = NULL;
  GSList *selected_sets = NULL;
  GSList *item = NULL;

  selected_sets = frogr_check_list_get_checked (FROGR_CHECK_LIST (self->check_list));
  if (selected_sets)
    {
      FrogrModel *model = NULL;

      for (item = self->pictures; item; item = g_slist_next (item))
        {
          picture = FROGR_PICTURE (item->data);

          /* frogr_picture_set_photosets expects transfer-full for photosets */
          g_slist_foreach (selected_sets, (GFunc) g_object_ref, NULL);
          frogr_picture_set_photosets (picture, g_slist_copy (selected_sets));
        }

      model = frogr_controller_get_model (frogr_controller_get_instance ());
      frogr_model_notify_changes_in_pictures (model);
    }
  g_slist_free (selected_sets);
}

static void
_dialog_response_cb (FrogrDialog *dialog, gint response, gpointer data)
{
  if (response == FROGR_RESPONSE_ACCEPT)
    {
      FrogrAddToSetDialog *self = NULL;

      self = FROGR_ADD_TO_SET_DIALOG (dialog);
      _update_pictures (self);
    }

  /* Destroy the dialog */
  frogr_window_destroy (GTK_WINDOW (dialog));
}

static void
_frogr_add_to_set_dialog_set_property (GObject *object,
                                       guint prop_id,
                                       const GValue *value,
                                       GParamSpec *pspec)
{
  switch (prop_id)
    {
    case PROP_PICTURES:
      _set_pictures (FROGR_ADD_TO_SET_DIALOG (object), g_value_get_pointer (value));
      break;
    case PROP_PHOTOSETS:
      _set_photosets (FROGR_ADD_TO_SET_DIALOG (object), g_value_get_pointer (value));
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
    }
}

static void
_frogr_add_to_set_dialog_get_property (GObject *object,
                                       guint prop_id,
                                       GValue *value,
                                       GParamSpec *pspec)
{
  FrogrAddToSetDialog *dialog = FROGR_ADD_TO_SET_DIALOG (object);

  switch (prop_id)
    {
    case PROP_PICTURES:
      g_value_set_pointer (value, dialog->pictures);
      break;
    case PROP_PHOTOSETS:
      g_value_set_pointer (value, dialog->photosets);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
    }
}

static void
_frogr_add_to_set_dialog_dispose (GObject *object)
{
  FrogrAddToSetDialog *dialog = FROGR_ADD_TO_SET_DIALOG (object);

  if (dialog->pictures)
    {
      g_slist_free_full (dialog->pictures, g_object_unref);
      dialog->pictures = NULL;
    }

   if (dialog->photosets)
    {
      g_slist_free_full (dialog->photosets, g_object_unref);
      dialog->photosets = NULL;
    }


  G_OBJECT_CLASS(frogr_add_to_set_dialog_parent_class)->dispose (object);
}

static void
frogr_add_to_set_dialog_class_init (FrogrAddToSetDialogClass *klass)
{
  GObjectClass *obj_class = (GObjectClass *)klass;
  GParamSpec *pspec;

  /* GObject signals */
  obj_class->set_property = _frogr_add_to_set_dialog_set_property;
  obj_class->get_property = _frogr_add_to_set_dialog_get_property;
  obj_class->dispose = _frogr_add_to_set_dialog_dispose;

  /* Install properties */
  pspec = g_param_spec_pointer ("pictures",
                                "pictures",
                                "List of pictures for "
                                "the 'add to set' dialog",
                                G_PARAM_READWRITE
                                | G_PARAM_CONSTRUCT_ONLY);
  g_object_class_install_property (obj_class, PROP_PICTURES, pspec);

  pspec = g_param_spec_pointer ("photosets",
                                "photosets",
                                "List of sets currently available "
                                "for the 'add to set' dialog",
                                G_PARAM_READWRITE
                                | G_PARAM_CONSTRUCT_ONLY);
  g_object_class_install_property (obj_class, PROP_PHOTOSETS, pspec);
}

static void
frogr_add_to_set_dialog_init (FrogrAddToSetDialog *self)
{
  GtkWidget *vbox = NULL;

  self->pictures = NULL;
  self->photosets = NULL;

  /* Create widgets */
  frogr_dialog_add_button (FROGR_DIALOG (self), _("_Cancel"), FROGR_RESPONSE_CANCEL);
  frogr_dialog_add_button (FROGR_DIALOG (self), _("_Add"), FROGR_RESPONSE_ACCEPT);

  vbox = frogr_dialog_get_content_area (FROGR_DIALOG (self));

  self->check_list = frogr_check_list_new (_("Title"));
  frogr_box_pack_start (GTK_BOX (vbox), self->check_list, TRUE, TRUE, 6);

  g_signal_connect (G_OBJECT (self), "response",
                    G_CALLBACK (_dialog_response_cb), NULL);

  frogr_dialog_set_default_response (FROGR_DIALOG (self), FROGR_RESPONSE_ACCEPT);

  gtk_window_set_default_size (GTK_WINDOW (self),
                               MINIMUM_WINDOW_WIDTH,
                               MINIMUM_WINDOW_HEIGHT);
}

/* Public API */

void
frogr_add_to_set_dialog_show (GtkWindow *parent,
                              const GSList *pictures,
                              const GSList *photosets)
{
  FrogrAddToSetDialog *self = NULL;
  GObject *new = NULL;

  new = g_object_new (FROGR_TYPE_ADD_TO_SET_DIALOG,
                      "title", _("Add to Sets"),
                      "modal", TRUE,
                      "pictures", pictures,
                      "photosets", photosets,
                      "transient-for", parent,
                      "resizable", TRUE,
                      "use-header-bar", USE_HEADER_BAR,
                      NULL);

  self = FROGR_ADD_TO_SET_DIALOG (new);

  _fill_dialog_with_data (self);

  gtk_window_present (GTK_WINDOW (self));
}
