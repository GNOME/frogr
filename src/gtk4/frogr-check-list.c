/*
 * frogr-check-list.c -- List of items that can be checked (GTK 4)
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

#include "frogr-check-list.h"

#include <config.h>
#include <glib/gi18n.h>


/* Each of the rows in the list */

#define FROGR_TYPE_CHECK_LIST_ROW (frogr_check_list_row_get_type())

G_DECLARE_FINAL_TYPE (FrogrCheckListRow, frogr_check_list_row, FROGR, CHECK_LIST_ROW, GObject)

struct _FrogrCheckListRow {
  GObject parent;

  GObject *item;
  gchar *name;
  gint n_elements;
  gboolean checked;
};

G_DEFINE_TYPE (FrogrCheckListRow, frogr_check_list_row, G_TYPE_OBJECT)

enum {
  PROP_0,
  PROP_NAME,
  PROP_N_ELEMENTS,
  PROP_CHECKED,
  N_PROPS
};

static GParamSpec *row_props[N_PROPS] = { NULL };

static void
_frogr_check_list_row_get_property (GObject *object, guint prop_id, GValue *value, GParamSpec *pspec)
{
  FrogrCheckListRow *row = FROGR_CHECK_LIST_ROW (object);

  switch (prop_id)
    {
    case PROP_NAME:
      g_value_set_string (value, row->name);
      break;
    case PROP_N_ELEMENTS:
      g_value_set_int (value, row->n_elements);
      break;
    case PROP_CHECKED:
      g_value_set_boolean (value, row->checked);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
    }
}

static void
_frogr_check_list_row_set_property (GObject *object, guint prop_id, const GValue *value, GParamSpec *pspec)
{
  FrogrCheckListRow *row = FROGR_CHECK_LIST_ROW (object);

  switch (prop_id)
    {
    case PROP_CHECKED:
      row->checked = g_value_get_boolean (value);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
    }
}

static void
_frogr_check_list_row_finalize (GObject *object)
{
  FrogrCheckListRow *row = FROGR_CHECK_LIST_ROW (object);

  g_clear_object (&row->item);
  g_free (row->name);

  G_OBJECT_CLASS (frogr_check_list_row_parent_class)->finalize (object);
}

static void
frogr_check_list_row_class_init (FrogrCheckListRowClass *klass)
{
  GObjectClass *obj_class = G_OBJECT_CLASS (klass);

  obj_class->get_property = _frogr_check_list_row_get_property;
  obj_class->set_property = _frogr_check_list_row_set_property;
  obj_class->finalize = _frogr_check_list_row_finalize;

  row_props[PROP_NAME] = g_param_spec_string ("name", NULL, NULL, NULL, G_PARAM_READABLE);
  row_props[PROP_N_ELEMENTS] = g_param_spec_int ("n-elements", NULL, NULL, 0, G_MAXINT, 0, G_PARAM_READABLE);
  row_props[PROP_CHECKED] = g_param_spec_boolean ("checked", NULL, NULL, FALSE,
                                                  G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
  g_object_class_install_properties (obj_class, N_PROPS, row_props);
}

static void
frogr_check_list_row_init (FrogrCheckListRow *row)
{
}


/* The list itself */

struct _FrogrCheckList {
  GtkWidget parent;

  GtkWidget *scrolled_window;
  GtkWidget *column_view;
  GListStore *store;
};

G_DEFINE_TYPE (FrogrCheckList, frogr_check_list, GTK_TYPE_WIDGET)


/* Private API */

static void
_on_row_checked_changed (FrogrCheckListRow *row, GParamSpec *pspec, gpointer data)
{
  GtkCheckButton *button = GTK_CHECK_BUTTON (data);

  if (gtk_check_button_get_active (button) != row->checked)
    gtk_check_button_set_active (button, row->checked);
}

static void
_on_check_button_toggled (GtkCheckButton *button, gpointer data)
{
  GtkListItem *list_item = GTK_LIST_ITEM (data);
  FrogrCheckListRow *row = FROGR_CHECK_LIST_ROW (gtk_list_item_get_item (list_item));
  gboolean active = gtk_check_button_get_active (button);

  if (row && row->checked != active)
    {
      row->checked = active;
      g_object_notify_by_pspec (G_OBJECT (row), row_props[PROP_CHECKED]);
    }
}

static void
_on_check_setup (GtkSignalListItemFactory *factory, GtkListItem *list_item, gpointer data)
{
  GtkWidget *button = gtk_check_button_new ();

  g_signal_connect (button, "toggled", G_CALLBACK (_on_check_button_toggled), list_item);
  gtk_list_item_set_child (list_item, button);
}

static void
_on_check_bind (GtkSignalListItemFactory *factory, GtkListItem *list_item, gpointer data)
{
  FrogrCheckListRow *row = FROGR_CHECK_LIST_ROW (gtk_list_item_get_item (list_item));
  GtkWidget *button = gtk_list_item_get_child (list_item);

  gtk_check_button_set_active (GTK_CHECK_BUTTON (button), row->checked);
  gtk_accessible_update_property (GTK_ACCESSIBLE (button),
                                  GTK_ACCESSIBLE_PROPERTY_LABEL, row->name,
                                  -1);

  /* The row can also be toggled by activating it */
  g_signal_connect_object (row, "notify::checked",
                           G_CALLBACK (_on_row_checked_changed), button, 0);
}

static void
_on_check_unbind (GtkSignalListItemFactory *factory, GtkListItem *list_item, gpointer data)
{
  FrogrCheckListRow *row = FROGR_CHECK_LIST_ROW (gtk_list_item_get_item (list_item));
  GtkWidget *button = gtk_list_item_get_child (list_item);

  g_signal_handlers_disconnect_by_func (row, _on_row_checked_changed, button);
}

static void
_on_label_setup (GtkSignalListItemFactory *factory, GtkListItem *list_item, gpointer data)
{
  GtkWidget *label = gtk_label_new (NULL);

  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_list_item_set_child (list_item, label);
}

static void
_on_name_bind (GtkSignalListItemFactory *factory, GtkListItem *list_item, gpointer data)
{
  FrogrCheckListRow *row = FROGR_CHECK_LIST_ROW (gtk_list_item_get_item (list_item));
  gtk_label_set_text (GTK_LABEL (gtk_list_item_get_child (list_item)), row->name);
}

static void
_on_n_elements_bind (GtkSignalListItemFactory *factory, GtkListItem *list_item, gpointer data)
{
  FrogrCheckListRow *row = FROGR_CHECK_LIST_ROW (gtk_list_item_get_item (list_item));
  g_autofree gchar *text = g_strdup_printf ("%d", row->n_elements);

  gtk_label_set_text (GTK_LABEL (gtk_list_item_get_child (list_item)), text);
}

static void
_on_column_view_activate (GtkColumnView *column_view, guint position, gpointer data)
{
  g_autoptr(FrogrCheckListRow) row = NULL;

  /* Activating a row (e.g. with Enter) toggles it */
  row = g_list_model_get_item (G_LIST_MODEL (gtk_column_view_get_model (column_view)), position);
  if (!row)
    return;

  row->checked = !row->checked;
  g_object_notify_by_pspec (G_OBJECT (row), row_props[PROP_CHECKED]);
}

static void
_add_column (FrogrCheckList *self, const gchar *title, GCallback setup, GCallback bind,
             GCallback unbind, GtkSorter *sorter, gboolean expand)
{
  GtkListItemFactory *factory = NULL;
  GtkColumnViewColumn *column = NULL;

  factory = gtk_signal_list_item_factory_new ();
  g_signal_connect (factory, "setup", setup, self);
  g_signal_connect (factory, "bind", bind, self);
  if (unbind)
    g_signal_connect (factory, "unbind", unbind, self);

  column = gtk_column_view_column_new (title, factory);
  gtk_column_view_column_set_sorter (column, sorter);
  gtk_column_view_column_set_expand (column, expand);
  gtk_column_view_append_column (GTK_COLUMN_VIEW (self->column_view), column);

  g_object_unref (sorter);
  g_object_unref (column);
}

static void
_frogr_check_list_dispose (GObject *object)
{
  FrogrCheckList *self = FROGR_CHECK_LIST (object);

  g_clear_pointer (&self->scrolled_window, gtk_widget_unparent);
  g_clear_object (&self->store);

  G_OBJECT_CLASS (frogr_check_list_parent_class)->dispose (object);
}

static void
frogr_check_list_class_init (FrogrCheckListClass *klass)
{
  GObjectClass *obj_class = G_OBJECT_CLASS (klass);

  obj_class->dispose = _frogr_check_list_dispose;

  gtk_widget_class_set_layout_manager_type (GTK_WIDGET_CLASS (klass), GTK_TYPE_BIN_LAYOUT);
}

static void
frogr_check_list_init (FrogrCheckList *self)
{
  self->store = g_list_store_new (FROGR_TYPE_CHECK_LIST_ROW);
}


/* Public API */

GtkWidget *
frogr_check_list_new (const gchar *name_title)
{
  FrogrCheckList *self = NULL;
  GtkSortListModel *sort_model = NULL;
  GtkSelectionModel *selection = NULL;
  GtkSorter *sorter = NULL;

  self = FROGR_CHECK_LIST (g_object_new (FROGR_TYPE_CHECK_LIST, NULL));

  self->column_view = gtk_column_view_new (NULL);
  gtk_column_view_set_reorderable (GTK_COLUMN_VIEW (self->column_view), FALSE);
  g_signal_connect (self->column_view, "activate", G_CALLBACK (_on_column_view_activate), self);

  sorter = GTK_SORTER (gtk_numeric_sorter_new (gtk_property_expression_new (FROGR_TYPE_CHECK_LIST_ROW, NULL, "checked")));
  _add_column (self, NULL, G_CALLBACK (_on_check_setup), G_CALLBACK (_on_check_bind),
               G_CALLBACK (_on_check_unbind), sorter, FALSE);

  sorter = GTK_SORTER (gtk_string_sorter_new (gtk_property_expression_new (FROGR_TYPE_CHECK_LIST_ROW, NULL, "name")));
  _add_column (self, name_title, G_CALLBACK (_on_label_setup), G_CALLBACK (_on_name_bind),
               NULL, sorter, FALSE);

  sorter = GTK_SORTER (gtk_numeric_sorter_new (gtk_property_expression_new (FROGR_TYPE_CHECK_LIST_ROW, NULL, "n-elements")));
  _add_column (self, _("Elements"), G_CALLBACK (_on_label_setup), G_CALLBACK (_on_n_elements_bind),
               NULL, sorter, TRUE);

  /* Clicking on the headers of the columns sorts the list */
  sort_model = gtk_sort_list_model_new (G_LIST_MODEL (g_object_ref (self->store)),
                                        g_object_ref (gtk_column_view_get_sorter (GTK_COLUMN_VIEW (self->column_view))));
  selection = GTK_SELECTION_MODEL (gtk_no_selection_new (G_LIST_MODEL (sort_model)));
  gtk_column_view_set_model (GTK_COLUMN_VIEW (self->column_view), selection);
  g_object_unref (selection);

  self->scrolled_window = frogr_scrolled_window_new (self->column_view, TRUE);
  gtk_widget_set_parent (self->scrolled_window, GTK_WIDGET (self));

  return GTK_WIDGET (self);
}

void
frogr_check_list_append (FrogrCheckList *self,
                         GObject *item,
                         const gchar *name,
                         gint n_elements,
                         gboolean checked)
{
  g_autoptr(FrogrCheckListRow) row = NULL;

  g_return_if_fail (FROGR_IS_CHECK_LIST (self));

  row = g_object_new (FROGR_TYPE_CHECK_LIST_ROW, NULL);
  row->item = item ? g_object_ref (item) : NULL;
  row->name = g_strdup (name);
  row->n_elements = n_elements;
  row->checked = checked;

  g_list_store_append (self->store, row);
}

GSList *
frogr_check_list_get_checked (FrogrCheckList *self)
{
  GSList *result = NULL;
  guint i;

  g_return_val_if_fail (FROGR_IS_CHECK_LIST (self), NULL);

  for (i = 0; i < g_list_model_get_n_items (G_LIST_MODEL (self->store)); i++)
    {
      g_autoptr(FrogrCheckListRow) row = g_list_model_get_item (G_LIST_MODEL (self->store), i);
      if (row->checked)
        result = g_slist_prepend (result, row->item);
    }

  return g_slist_reverse (result);
}
