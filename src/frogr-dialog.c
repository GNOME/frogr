/*
 * frogr-dialog.c -- Base class for frogr's dialogs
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

#include "frogr-dialog.h"

#include "frogr-gtk-compat.h"

#include <config.h>

#define RESPONSE_KEY "frogr-dialog-response"

typedef struct {
  GtkWidget *content_area;
  GtkWidget *header_bar;
  GtkWidget *action_area;
  GSList *buttons;
  gboolean use_header_bar;
  gboolean constructed;
  FrogrResponseType default_response;
} FrogrDialogPrivate;

G_DEFINE_TYPE_WITH_PRIVATE (FrogrDialog, frogr_dialog, GTK_TYPE_WINDOW)

/* Properties */
enum  {
  PROP_0,
  PROP_USE_HEADER_BAR
};

/* Signals */
enum {
  RESPONSE,
  N_SIGNALS
};

static guint signals[N_SIGNALS] = { 0 };


/* Private API */

static GtkWidget *
_get_button_for_response (FrogrDialog *self, FrogrResponseType response)
{
  FrogrDialogPrivate *priv = frogr_dialog_get_instance_private (self);
  GSList *item = NULL;

  for (item = priv->buttons; item; item = g_slist_next (item))
    {
      if (GPOINTER_TO_INT (g_object_get_data (G_OBJECT (item->data), RESPONSE_KEY)) == (gint) response)
        return GTK_WIDGET (item->data);
    }

  return NULL;
}

static void
_place_button (FrogrDialog *self, GtkWidget *button)
{
  FrogrDialogPrivate *priv = frogr_dialog_get_instance_private (self);
  FrogrResponseType response;

  response = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), RESPONSE_KEY));
  if (priv->header_bar)
    {
      /* Cancel buttons go on the left, like with GtkDialog */
      if (response == FROGR_RESPONSE_CANCEL)
        frogr_header_bar_pack_start (GTK_HEADER_BAR (priv->header_bar), button);
      else
        frogr_header_bar_pack_end (GTK_HEADER_BAR (priv->header_bar), button);
      gtk_widget_set_visible (button, TRUE);
    }
  else
    frogr_box_append (GTK_BOX (priv->action_area), button);
}

static void
_button_clicked_cb (GtkButton *button, gpointer data)
{
  FrogrResponseType response;

  response = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), RESPONSE_KEY));
  frogr_dialog_response (FROGR_DIALOG (data), response);
}

static gboolean
_close_request_cb (GtkWindow *window, gpointer data)
{
  frogr_dialog_response (FROGR_DIALOG (window), FROGR_RESPONSE_DELETE_EVENT);
  return TRUE;
}

static void
_escape_pressed_cb (GtkWidget *widget, gpointer data)
{
  frogr_dialog_response (FROGR_DIALOG (widget), FROGR_RESPONSE_DELETE_EVENT);
}

static void
_frogr_dialog_set_property (GObject *object,
                            guint prop_id,
                            const GValue *value,
                            GParamSpec *pspec)
{
  FrogrDialogPrivate *priv = frogr_dialog_get_instance_private (FROGR_DIALOG (object));

  switch (prop_id)
    {
    case PROP_USE_HEADER_BAR:
      priv->use_header_bar = g_value_get_boolean (value);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
    }
}

static void
_frogr_dialog_get_property (GObject *object,
                            guint prop_id,
                            GValue *value,
                            GParamSpec *pspec)
{
  FrogrDialogPrivate *priv = frogr_dialog_get_instance_private (FROGR_DIALOG (object));

  switch (prop_id)
    {
    case PROP_USE_HEADER_BAR:
      g_value_set_boolean (value, priv->use_header_bar);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
    }
}

static void
_frogr_dialog_constructed (GObject *object)
{
  FrogrDialog *self = FROGR_DIALOG (object);
  FrogrDialogPrivate *priv = frogr_dialog_get_instance_private (self);
  GSList *item = NULL;

  G_OBJECT_CLASS (frogr_dialog_parent_class)->constructed (object);

  /* Buttons go either in the header bar or at the bottom */
  if (priv->use_header_bar)
    priv->header_bar = frogr_header_bar_new_for_window (GTK_WINDOW (self), FALSE);
  else
    {
      priv->action_area = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
      gtk_widget_set_halign (priv->action_area, GTK_ALIGN_END);
      gtk_widget_set_margin_start (priv->action_area, 12);
      gtk_widget_set_margin_end (priv->action_area, 12);
      gtk_widget_set_margin_bottom (priv->action_area, 12);
      frogr_box_append (GTK_BOX (gtk_widget_get_parent (priv->content_area)), priv->action_area);
    }

  /* Place the buttons added before knowing where to put them */
  for (item = priv->buttons; item; item = g_slist_next (item))
    _place_button (self, GTK_WIDGET (item->data));

  priv->constructed = TRUE;
  if (priv->default_response != FROGR_RESPONSE_NONE)
    frogr_dialog_set_default_response (self, priv->default_response);
}

static void
_frogr_dialog_dispose (GObject *object)
{
  FrogrDialogPrivate *priv = frogr_dialog_get_instance_private (FROGR_DIALOG (object));

  g_clear_pointer (&priv->buttons, g_slist_free);

  G_OBJECT_CLASS (frogr_dialog_parent_class)->dispose (object);
}

static void
frogr_dialog_class_init (FrogrDialogClass *klass)
{
  GObjectClass *obj_class = G_OBJECT_CLASS (klass);
  GParamSpec *pspec;

  obj_class->set_property = _frogr_dialog_set_property;
  obj_class->get_property = _frogr_dialog_get_property;
  obj_class->constructed = _frogr_dialog_constructed;
  obj_class->dispose = _frogr_dialog_dispose;

  pspec = g_param_spec_boolean ("use-header-bar",
                                "use-header-bar",
                                "Whether to place the buttons in a header bar",
                                FALSE,
                                G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY);
  g_object_class_install_property (obj_class, PROP_USE_HEADER_BAR, pspec);

  frogr_widget_class_set_dialog_role (GTK_WIDGET_CLASS (klass));

  signals[RESPONSE] =
    g_signal_new ("response",
                  G_OBJECT_CLASS_TYPE (klass),
                  G_SIGNAL_RUN_LAST,
                  0, NULL, NULL, NULL,
                  G_TYPE_NONE, 1, G_TYPE_INT);
}

static void
frogr_dialog_init (FrogrDialog *self)
{
  FrogrDialogPrivate *priv = frogr_dialog_get_instance_private (self);
  GtkWidget *vbox = NULL;

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
  frogr_window_set_child (GTK_WINDOW (self), vbox);

  priv->content_area = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  gtk_widget_set_vexpand (priv->content_area, TRUE);
  gtk_widget_set_margin_start (priv->content_area, 12);
  gtk_widget_set_margin_end (priv->content_area, 12);
  gtk_widget_set_margin_top (priv->content_area, 12);
  gtk_widget_set_margin_bottom (priv->content_area, 12);
  frogr_box_append (GTK_BOX (vbox), priv->content_area);

  gtk_window_set_destroy_with_parent (GTK_WINDOW (self), TRUE);
  frogr_window_set_dialog_hints (GTK_WINDOW (self));

  frogr_window_connect_close_request (GTK_WINDOW (self), _close_request_cb, NULL);
  frogr_window_add_shortcut (GTK_WINDOW (self), GDK_KEY_Escape, _escape_pressed_cb, NULL);
}


/* Public API */

GtkWidget *
frogr_dialog_new (GtkWindow *parent, const gchar *title)
{
  return GTK_WIDGET (g_object_new (FROGR_TYPE_DIALOG,
                                   "modal", TRUE,
                                   "transient-for", parent,
                                   "title", title,
                                   "use-header-bar", USE_HEADER_BAR,
                                   NULL));
}

GtkWidget *
frogr_dialog_get_content_area (FrogrDialog *self)
{
  FrogrDialogPrivate *priv = NULL;

  g_return_val_if_fail (FROGR_IS_DIALOG (self), NULL);

  priv = frogr_dialog_get_instance_private (self);
  return priv->content_area;
}

GtkWidget *
frogr_dialog_add_button (FrogrDialog *self, const gchar *mnemonic, FrogrResponseType response)
{
  FrogrDialogPrivate *priv = NULL;
  GtkWidget *button = NULL;

  g_return_val_if_fail (FROGR_IS_DIALOG (self), NULL);

  priv = frogr_dialog_get_instance_private (self);

  button = gtk_button_new_with_mnemonic (mnemonic);
  g_object_set_data (G_OBJECT (button), RESPONSE_KEY, GINT_TO_POINTER (response));
  g_signal_connect (button, "clicked", G_CALLBACK (_button_clicked_cb), self);

  /* Buttons can be added by subclasses before being constructed */
  if (priv->constructed)
    _place_button (self, button);

  priv->buttons = g_slist_append (priv->buttons, button);
  return button;
}

void
frogr_dialog_set_default_response (FrogrDialog *self, FrogrResponseType response)
{
  FrogrDialogPrivate *priv = NULL;
  GtkWidget *button = NULL;

  g_return_if_fail (FROGR_IS_DIALOG (self));

  priv = frogr_dialog_get_instance_private (self);
  priv->default_response = response;

  /* Wait for the buttons to be in place */
  if (!priv->constructed)
    return;

  button = _get_button_for_response (self, response);
  if (!button)
    return;

  frogr_widget_add_css_class (button, "suggested-action");
  frogr_window_set_default_widget (GTK_WINDOW (self), button);
}

void
frogr_dialog_set_response_sensitive (FrogrDialog *self, FrogrResponseType response, gboolean sensitive)
{
  GtkWidget *button = NULL;

  g_return_if_fail (FROGR_IS_DIALOG (self));

  button = _get_button_for_response (self, response);
  if (button)
    gtk_widget_set_sensitive (button, sensitive);
}

void
frogr_dialog_response (FrogrDialog *self, FrogrResponseType response)
{
  g_return_if_fail (FROGR_IS_DIALOG (self));
  g_signal_emit (self, signals[RESPONSE], 0, response);
}
