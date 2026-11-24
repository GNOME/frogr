/*
 * frogr-add-to-group-dialog.c -- 'Add to group' dialog
 *
 * Copyright (C) 2010-2018 Mario Sanchez Prada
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

#include "frogr-add-to-group-dialog.h"

#include "frogr-check-list.h"
#include "frogr-controller.h"
#include "frogr-group.h"
#include "frogr-gtk-compat.h"
#include "frogr-model.h"
#include "frogr-picture.h"

#include <config.h>
#include <glib/gi18n.h>

#define MINIMUM_WINDOW_WIDTH 400
#define MINIMUM_WINDOW_HEIGHT 400


struct _FrogrAddToGroupDialog {
  FrogrDialog parent;

  GtkWidget *check_list;

  GSList *pictures;
  GSList *groups;
};

G_DEFINE_TYPE (FrogrAddToGroupDialog, frogr_add_to_group_dialog, FROGR_TYPE_DIALOG)


/* Properties */
enum  {
  PROP_0,
  PROP_PICTURES,
  PROP_GROUPS
};



/* Prototypes */

static void _set_pictures (FrogrAddToGroupDialog *self, const GSList *pictures);

static void _set_groups (FrogrAddToGroupDialog *self, const GSList *groups);

static void _fill_dialog_with_data (FrogrAddToGroupDialog *self);

static void _update_pictures (FrogrAddToGroupDialog *self);

static void _dialog_response_cb (FrogrDialog *dialog, gint response, gpointer data);

/* Private API */

static void
_set_pictures (FrogrAddToGroupDialog *self, const GSList *pictures)
{
  self->pictures = g_slist_copy ((GSList*) pictures);
  g_slist_foreach (self->pictures, (GFunc)g_object_ref, NULL);
}

static void _set_groups (FrogrAddToGroupDialog *self, const GSList *groups)
{
  self->groups = g_slist_copy ((GSList*)groups);
  g_slist_foreach (self->groups, (GFunc)g_object_ref, NULL);
}

static void
_fill_dialog_with_data (FrogrAddToGroupDialog *self)
{
  GSList *current = NULL;

  /* Show the groups, checked if all the pictures are in them already */
  for (current = self->groups; current; current = g_slist_next (current))
    {
      FrogrGroup *group = NULL;
      GSList *p_item = NULL;
      gboolean do_check = TRUE;

      if (!FROGR_IS_GROUP (current->data))
        continue;

      group = FROGR_GROUP (current->data);
      for (p_item = self->pictures; p_item; p_item = g_slist_next (p_item))
        {
          if (!frogr_picture_in_group (FROGR_PICTURE (p_item->data), group))
            {
              do_check = FALSE;
              break;
            }
        }

      frogr_check_list_append (FROGR_CHECK_LIST (self->check_list), G_OBJECT (group),
                               frogr_group_get_name (group),
                               frogr_group_get_n_photos (group),
                               do_check);
    }
}

static void
_update_pictures (FrogrAddToGroupDialog *self)
{
  FrogrPicture *picture = NULL;
  GSList *selected_groups = NULL;
  GSList *item = NULL;

  selected_groups = frogr_check_list_get_checked (FROGR_CHECK_LIST (self->check_list));
  if (selected_groups)
    {
      FrogrModel *model = NULL;

      for (item = self->pictures; item; item = g_slist_next (item))
        {
          picture = FROGR_PICTURE (item->data);

          /* frogr_picture_set_groups expects transfer-full for groups */
          g_slist_foreach (selected_groups, (GFunc) g_object_ref, NULL);
          frogr_picture_set_groups (picture, g_slist_copy (selected_groups));
        }

      model = frogr_controller_get_model (frogr_controller_get_instance ());
      frogr_model_notify_changes_in_pictures (model);
    }
  g_slist_free (selected_groups);
}

static void
_dialog_response_cb (FrogrDialog *dialog, gint response, gpointer data)
{
  if (response == FROGR_RESPONSE_ACCEPT)
    {
      FrogrAddToGroupDialog *self = NULL;

      self = FROGR_ADD_TO_GROUP_DIALOG (dialog);
      _update_pictures (self);
    }

  /* Destroy the dialog */
  frogr_window_destroy (GTK_WINDOW (dialog));
}

static void
_frogr_add_to_group_dialog_set_property (GObject *object,
                                         guint prop_id,
                                         const GValue *value,
                                         GParamSpec *pspec)
{
  switch (prop_id)
    {
    case PROP_PICTURES:
      _set_pictures (FROGR_ADD_TO_GROUP_DIALOG (object), g_value_get_pointer (value));
      break;
    case PROP_GROUPS:
      _set_groups (FROGR_ADD_TO_GROUP_DIALOG (object), g_value_get_pointer (value));
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
    }
}

static void
_frogr_add_to_group_dialog_get_property (GObject *object,
                                         guint prop_id,
                                         GValue *value,
                                         GParamSpec *pspec)
{
  FrogrAddToGroupDialog *dialog = FROGR_ADD_TO_GROUP_DIALOG (object);

  switch (prop_id)
    {
    case PROP_PICTURES:
      g_value_set_pointer (value, dialog->pictures);
      break;
    case PROP_GROUPS:
      g_value_set_pointer (value, dialog->groups);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
    }
}

static void
_frogr_add_to_group_dialog_dispose (GObject *object)
{
  FrogrAddToGroupDialog *dialog = FROGR_ADD_TO_GROUP_DIALOG (object);

  if (dialog->pictures)
    {
      g_slist_free_full (dialog->pictures, g_object_unref);
      dialog->pictures = NULL;
    }

   if (dialog->groups)
    {
      g_slist_free_full (dialog->groups, g_object_unref);
      dialog->groups = NULL;
    }


  G_OBJECT_CLASS(frogr_add_to_group_dialog_parent_class)->dispose (object);
}

static void
frogr_add_to_group_dialog_class_init (FrogrAddToGroupDialogClass *klass)
{
  GObjectClass *obj_class = (GObjectClass *)klass;
  GParamSpec *pspec;

  /* GObject signals */
  obj_class->set_property = _frogr_add_to_group_dialog_set_property;
  obj_class->get_property = _frogr_add_to_group_dialog_get_property;
  obj_class->dispose = _frogr_add_to_group_dialog_dispose;

  /* Install properties */
  pspec = g_param_spec_pointer ("pictures",
                                "pictures",
                                "List of pictures for "
                                "the 'add to group' dialog",
                                G_PARAM_READWRITE
                                | G_PARAM_CONSTRUCT_ONLY);
  g_object_class_install_property (obj_class, PROP_PICTURES, pspec);

  pspec = g_param_spec_pointer ("groups",
                                "groups",
                                "List of groups currently available "
                                "for the 'add to group' dialog",
                                G_PARAM_READWRITE
                                | G_PARAM_CONSTRUCT_ONLY);
  g_object_class_install_property (obj_class, PROP_GROUPS, pspec);
}

static void
frogr_add_to_group_dialog_init (FrogrAddToGroupDialog *self)
{
  GtkWidget *vbox = NULL;

  self->pictures = NULL;
  self->groups = NULL;

  /* Create widgets */
  frogr_dialog_add_button (FROGR_DIALOG (self), _("_Cancel"), FROGR_RESPONSE_CANCEL);
  frogr_dialog_add_button (FROGR_DIALOG (self), _("_Add"), FROGR_RESPONSE_ACCEPT);

  vbox = frogr_dialog_get_content_area (FROGR_DIALOG (self));

  self->check_list = frogr_check_list_new (_("Name"));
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
frogr_add_to_group_dialog_show (GtkWindow *parent,
                                const GSList *pictures,
                                const GSList *groups)
{
  FrogrAddToGroupDialog *self = NULL;
  GObject *new = NULL;

  new = g_object_new (FROGR_TYPE_ADD_TO_GROUP_DIALOG,
                      "title", _("Add to Groups"),
                      "modal", TRUE,
                      "pictures", pictures,
                      "groups", groups,
                      "transient-for", parent,
                      "resizable", TRUE,
                      "use-header-bar", USE_HEADER_BAR,
                      NULL);

  self = FROGR_ADD_TO_GROUP_DIALOG (new);

  _fill_dialog_with_data (self);

  gtk_window_present (GTK_WINDOW (self));
}
