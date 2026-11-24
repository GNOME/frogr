/*
 * frogr-check-list.c -- List of items that can be checked (GTK 3)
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

#include "frogr-check-list.h"

#include <config.h>
#include <glib/gi18n.h>

struct _FrogrCheckList {
  GtkBin parent;

  GtkWidget *treeview;
  GtkListStore *list_store;
  gint n_items;
};

G_DEFINE_TYPE (FrogrCheckList, frogr_check_list, GTK_TYPE_BIN)

/* Columns of the list store */
enum {
  CHECKBOX_COL,
  NAME_COL,
  N_ELEMENTS_COL,
  ITEM_COL,
  INDEX_COL,
  N_COLS
};

#define COLUMN_ID_KEY "frogr-column-id"


/* Private API */

static void
_toggled_cb (GtkCellRendererToggle *celltoggle, gchar *path_string, gpointer data)
{
  FrogrCheckList *self = FROGR_CHECK_LIST (data);
  GtkTreeModel *model = GTK_TREE_MODEL (self->list_store);
  GtkTreeIter iter;
  gboolean active = FALSE;

  if (!gtk_tree_model_get_iter_from_string (model, &iter, path_string))
    return;

  gtk_tree_model_get (model, &iter, CHECKBOX_COL, &active, -1);
  gtk_list_store_set (self->list_store, &iter, CHECKBOX_COL, !active, -1);
}

static void
_column_clicked_cb (GtkTreeViewColumn *col, gpointer data)
{
  FrogrCheckList *self = FROGR_CHECK_LIST (data);
  GtkSortType new_order;
  gint col_id;

  col_id = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (col), COLUMN_ID_KEY));
  new_order = gtk_tree_view_column_get_sort_order (col) == GTK_SORT_ASCENDING
    ? GTK_SORT_DESCENDING : GTK_SORT_ASCENDING;

  gtk_tree_view_column_set_sort_order (col, new_order);
  gtk_tree_sortable_set_sort_column_id (GTK_TREE_SORTABLE (self->list_store), col_id, new_order);
}

static void
_add_column (FrogrCheckList *self, const gchar *title, GtkCellRenderer *renderer,
             const gchar *attribute, gint col_id, GtkSortType initial_order)
{
  GtkTreeViewColumn *col = NULL;

  col = gtk_tree_view_column_new_with_attributes (title, renderer, attribute, col_id, NULL);
  gtk_tree_view_column_set_clickable (col, TRUE);
  gtk_tree_view_column_set_sort_order (col, initial_order);
  g_object_set_data (G_OBJECT (col), COLUMN_ID_KEY, GINT_TO_POINTER (col_id));
  g_signal_connect (col, "clicked", G_CALLBACK (_column_clicked_cb), self);

  gtk_tree_view_append_column (GTK_TREE_VIEW (self->treeview), col);
}

static void
_frogr_check_list_dispose (GObject *object)
{
  FrogrCheckList *self = FROGR_CHECK_LIST (object);

  if (self->list_store)
    {
      gtk_list_store_clear (self->list_store);
      g_clear_object (&self->list_store);
    }

  G_OBJECT_CLASS (frogr_check_list_parent_class)->dispose (object);
}

static void
frogr_check_list_class_init (FrogrCheckListClass *klass)
{
  GObjectClass *obj_class = G_OBJECT_CLASS (klass);

  obj_class->dispose = _frogr_check_list_dispose;
}

static void
frogr_check_list_init (FrogrCheckList *self)
{
  self->list_store = gtk_list_store_new (N_COLS, G_TYPE_BOOLEAN, G_TYPE_STRING,
                                         G_TYPE_INT, G_TYPE_OBJECT, G_TYPE_INT);
  self->treeview = gtk_tree_view_new_with_model (GTK_TREE_MODEL (self->list_store));
  self->n_items = 0;
}


/* Public API */

GtkWidget *
frogr_check_list_new (const gchar *name_title)
{
  FrogrCheckList *self = NULL;
  GtkCellRenderer *renderer = NULL;
  GtkWidget *scrolled_window = NULL;

  self = FROGR_CHECK_LIST (g_object_new (FROGR_TYPE_CHECK_LIST, NULL));

  renderer = gtk_cell_renderer_toggle_new ();
  g_signal_connect (renderer, "toggled", G_CALLBACK (_toggled_cb), self);
  _add_column (self, NULL, renderer, "active", CHECKBOX_COL, GTK_SORT_ASCENDING);

  _add_column (self, name_title, gtk_cell_renderer_text_new (), "text", NAME_COL, GTK_SORT_DESCENDING);
  _add_column (self, _("Elements"), gtk_cell_renderer_text_new (), "text", N_ELEMENTS_COL, GTK_SORT_DESCENDING);

  scrolled_window = frogr_scrolled_window_new (self->treeview, TRUE);
  gtk_container_add (GTK_CONTAINER (self), scrolled_window);
  gtk_widget_show (scrolled_window);

  return GTK_WIDGET (self);
}

void
frogr_check_list_append (FrogrCheckList *self,
                         GObject *item,
                         const gchar *name,
                         gint n_elements,
                         gboolean checked)
{
  GtkTreeIter iter;

  g_return_if_fail (FROGR_IS_CHECK_LIST (self));

  gtk_list_store_append (self->list_store, &iter);
  gtk_list_store_set (self->list_store, &iter,
                      CHECKBOX_COL, checked,
                      NAME_COL, name,
                      N_ELEMENTS_COL, n_elements,
                      ITEM_COL, item,
                      INDEX_COL, self->n_items++,
                      -1);
}

GSList *
frogr_check_list_get_checked (FrogrCheckList *self)
{
  GtkTreeModel *model = NULL;
  GtkTreeIter iter;
  g_autofree GObject **checked = NULL;
  GSList *result = NULL;
  gint i;

  g_return_val_if_fail (FROGR_IS_CHECK_LIST (self), NULL);

  model = GTK_TREE_MODEL (self->list_store);
  if (!gtk_tree_model_get_iter_first (model, &iter))
    return NULL;

  /* Use the order in which items were appended, whatever the sorting */
  checked = g_new0 (GObject *, self->n_items);
  do
    {
      g_autoptr(GObject) item = NULL;
      gboolean active = FALSE;
      gint index = 0;

      gtk_tree_model_get (model, &iter, CHECKBOX_COL, &active, ITEM_COL, &item, INDEX_COL, &index, -1);
      if (active)
        checked[index] = item;
    }
  while (gtk_tree_model_iter_next (model, &iter));

  for (i = self->n_items - 1; i >= 0; i--)
    {
      if (checked[i])
        result = g_slist_prepend (result, checked[i]);
    }

  return result;
}
