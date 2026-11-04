/*
 * frogr-picture-grid.c -- Grid of thumbnails for the pictures loaded (GTK 3)
 *
 * Copyright (C) 2009-2026 Mario Sanchez Prada
 *           (C) 2011 Joaquim Rocha
 * Authors:
 *   Joaquim Rocha <jrocha@igalia.com>
 *   Mario Sanchez Prada <msanchez@gnome.org>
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

#include "frogr-picture-grid.h"

#include "frogr-global-defs.h"

#include <config.h>

struct _FrogrPictureGrid {
  GtkBin parent;

  GtkWidget *icon_view;
  GtkListStore *list_store;
  GtkWidget *context_menu;

  FrogrPictureGridTooltipFunc tooltip_func;
  gpointer tooltip_data;

  GtkTreePath *reference_path;
  gboolean locked;
};

G_DEFINE_TYPE (FrogrPictureGrid, frogr_picture_grid, GTK_TYPE_BIN)

/* Columns of the list store */
enum {
  PIXBUF_COL,
  FPICTURE_COL,
  N_COLS
};

/* Signals */
enum {
  SELECTION_CHANGED,
  PICTURE_ACTIVATED,
  FILES_DROPPED,
  N_SIGNALS
};

static guint signals[N_SIGNALS] = { 0 };


/* Private API */

static gboolean
_get_iter_for_picture (FrogrPictureGrid *self, FrogrPicture *picture, GtkTreeIter *iter)
{
  GtkTreeModel *model = GTK_TREE_MODEL (self->list_store);

  if (!gtk_tree_model_get_iter_first (model, iter))
    return FALSE;

  do
    {
      g_autoptr(FrogrPicture) picture_from_model = NULL;

      gtk_tree_model_get (model, iter, FPICTURE_COL, &picture_from_model, -1);
      if (picture_from_model == picture)
        return TRUE;
    }
  while (gtk_tree_model_iter_next (model, iter));

  return FALSE;
}

static gboolean
_has_pictures (FrogrPictureGrid *self)
{
  GtkTreeIter iter;
  return gtk_tree_model_get_iter_first (GTK_TREE_MODEL (self->list_store), &iter);
}

static void
_clear_reference_path (FrogrPictureGrid *self)
{
  g_clear_pointer (&self->reference_path, gtk_tree_path_free);
}

static void
_update_reference_path (FrogrPictureGrid *self, GtkTreePath *new_path)
{
  _clear_reference_path (self);
  if (new_path)
    self->reference_path = gtk_tree_path_copy (new_path);
}

static void
_show_context_menu (FrogrPictureGrid *self, gint x, gint y)
{
  GdkRectangle rect = { x, y, 1, 1 };

  if (!self->context_menu)
    return;

  gtk_popover_set_pointing_to (GTK_POPOVER (self->context_menu), &rect);
  gtk_popover_popup (GTK_POPOVER (self->context_menu));
}

static void
_handle_selection_for_button_event_and_path (FrogrPictureGrid *self,
                                             GdkEventButton *event,
                                             GtkTreePath *path)
{
  GtkIconView *icon_view = GTK_ICON_VIEW (self->icon_view);
  gboolean using_primary_key = event->state & GDK_CONTROL_MASK;
  gboolean using_shift_key = event->state & GDK_SHIFT_MASK;
  gboolean is_single_click = event->type == GDK_BUTTON_PRESS;
  gboolean is_double_click = event->type == GDK_2BUTTON_PRESS;
  gboolean is_primary_btn = event->button == 1;
  gboolean path_selected = gtk_icon_view_path_is_selected (icon_view, path);

  /* Clicking with the secondary button in a selected element means
     we just want to open the contextual menu, so do nothing */
  if (path_selected && !is_primary_btn)
    return;

  /* Handle simple cases (no modifiers) */
  if (!using_primary_key && !using_shift_key)
    {
      gint n_selected_pictures = frogr_picture_grid_get_n_selected (self);

      if (!is_double_click)
        frogr_picture_grid_unselect_all (self);

      /* We will just select the pointed element if it's not selected yet
         or if it is, but it belongs to a multiple selection previously done */
      if (!path_selected || n_selected_pictures > 1)
        {
          gtk_icon_view_select_path (icon_view, path);
          _update_reference_path (self, path);
        }

      /* Already handled */
      return;
    }

  /* Handle special cases with Control/Command */
  if (using_primary_key)
    {
      /* Ignore double and triple clicks with Control/Command (treat them as separate clicks) */
      if (!is_single_click)
        return;

      /* When combined with Shift and clicking in a not previously selected
         item, we will just extend the selection through the 'Shift' code path. */
      if (!using_shift_key || path_selected)
        {
          if (!using_shift_key)
            _clear_reference_path (self);

          if (path_selected)
            gtk_icon_view_unselect_path (icon_view, path);
          else
            {
              gtk_icon_view_select_path (icon_view, path);
              _update_reference_path (self, path);
            }

          /* Already handled */
          return;
        }
    }

  /* Finally, handle special cases with Shift */
  if (self->reference_path)
    {
      GtkTreeIter start_iter;
      if (gtk_tree_model_get_iter (GTK_TREE_MODEL (self->list_store), &start_iter, self->reference_path))
        {
          GtkTreePath *start_path = self->reference_path;
          GtkTreePath *end_path = path;
          GtkTreePath *current_path = NULL;

          /* Swap paths if needed */
          if (gtk_tree_path_compare (start_path, end_path) > 0)
            {
              GtkTreePath *tmp_path = start_path;
              start_path = end_path;
              end_path = tmp_path;
            }

          /* If not using Control/Command (otherwise we would keep the current selection)
             we first unselect everything and then start selecting, but keeping
             the reference icon anyway, since we will just extend from there */
          if (!using_primary_key)
            gtk_icon_view_unselect_all (icon_view);

          current_path = gtk_tree_path_copy (start_path);
          while (gtk_tree_path_compare (current_path, end_path) <= 0)
            {
              gtk_icon_view_select_path (icon_view, current_path);
              gtk_tree_path_next(current_path);
            }
          gtk_tree_path_free (current_path);
        }

      /* Already handled */
      return;
    }

  /* If nothing was previously selected when using Shift, treat it as a normal click */
  gtk_icon_view_select_path (icon_view, path);
  _update_reference_path (self, path);
}

static gboolean
_on_icon_view_button_press_event (GtkWidget *widget,
                                  GdkEventButton *event,
                                  gpointer data)
{
  FrogrPictureGrid *self = FROGR_PICTURE_GRID (data);
  gboolean using_primary_key = event->state & GDK_CONTROL_MASK;
  gboolean using_shift_key = event->state & GDK_SHIFT_MASK;
  GtkTreePath *new_path = NULL;

  /* Grab the focus, as we will be handling events manually */
  gtk_widget_grab_focus(widget);

  /* Actions are not allowed while locked */
  if (self->locked)
    return TRUE;

  /* Only left and right clicks are supported */
  if (event->button != 1 && event->button != 3)
    return TRUE;

  /* Do nothing if there's no picture loaded yet */
  if (!_has_pictures (self))
    return TRUE;

  /* Check if we clicked on top of an item */
  if (gtk_icon_view_get_item_at_pos (GTK_ICON_VIEW (self->icon_view),
                                     event->x, event->y, &new_path, NULL))
    {
      gboolean is_primary_btn = event->button == 1;
      gboolean is_single_click = event->type == GDK_BUTTON_PRESS;
      gboolean is_double_click = event->type == GDK_2BUTTON_PRESS;

      /* Decide whether we need to change the selection and how */
      _handle_selection_for_button_event_and_path (self, event, new_path);

      /* Perform the right action: activate picture or show ctxt menu */
      if (is_primary_btn && is_double_click && !using_primary_key)
        {
          g_signal_emit (self, signals[PICTURE_ACTIVATED], 0);
        }
      else if (!is_primary_btn && is_single_click)
        {
          gint dx, dy;

          /* Event coordinates are relative to the bin window */
          gtk_icon_view_convert_widget_to_bin_window_coords (GTK_ICON_VIEW (self->icon_view),
                                                             0, 0, &dx, &dy);
          _show_context_menu (self, event->x - dx, event->y - dy);
        }

      /* Free */
      gtk_tree_path_free (new_path);
      return TRUE;
    }

  /* Make sure we reset everything if simply clicking outside of any picture*/
  if (!using_primary_key && !using_shift_key)
    frogr_picture_grid_unselect_all (self);

  return FALSE;
}

static gboolean
_on_icon_view_key_press_event (GtkWidget *widget,
                               GdkEventKey *event,
                               gpointer data)
{
  FrogrPictureGrid *self = FROGR_PICTURE_GRID (data);

  /* Actions are not allowed while locked */
  if (self->locked)
    return TRUE;

  /* Do nothing if there's no picture loaded yet */
  if (!_has_pictures (self))
    return TRUE;

  /* Show contextual menu if pressed the 'Menu' key */
  if (event->type == GDK_KEY_PRESS && event->keyval == GDK_KEY_Menu
      && frogr_picture_grid_get_n_selected (self) > 0)
    {
      GList *selected_items = NULL;
      GdkRectangle rect;

      /* Point to the first selected picture */
      selected_items = gtk_icon_view_get_selected_items (GTK_ICON_VIEW (self->icon_view));
      gtk_icon_view_get_cell_rect (GTK_ICON_VIEW (self->icon_view), selected_items->data, NULL, &rect);
      g_list_free_full (selected_items, (GDestroyNotify) gtk_tree_path_free);

      _show_context_menu (self, rect.x + rect.width / 2, rect.y + rect.height / 2);
      return TRUE;
    }

  return FALSE;
}

static gboolean
_on_icon_view_query_tooltip (GtkWidget *icon_view,
                             gint x, gint y,
                             gboolean keyboard_mode,
                             GtkTooltip *tooltip,
                             gpointer data)
{
  FrogrPictureGrid *self = FROGR_PICTURE_GRID (data);
  g_autoptr(FrogrPicture) picture = NULL;
  g_autofree gchar *markup = NULL;
  GtkTreePath *path = NULL;
  GtkTreeIter iter;
  gint bw_x;
  gint bw_y;

  /* No tooltips in keyboard mode... yet */
  if (keyboard_mode || !self->tooltip_func)
    return FALSE;

  /* Check whether we're asking for a tooltip over a picture */
  gtk_icon_view_convert_widget_to_bin_window_coords (GTK_ICON_VIEW (icon_view),
                                                     x, y, &bw_x, &bw_y);
  if (!gtk_icon_view_get_item_at_pos (GTK_ICON_VIEW (icon_view), bw_x, bw_y, &path, NULL))
    return FALSE;

  gtk_tree_model_get_iter (GTK_TREE_MODEL (self->list_store), &iter, path);
  gtk_tree_model_get (GTK_TREE_MODEL (self->list_store), &iter, FPICTURE_COL, &picture, -1);
  gtk_tree_path_free (path);

  if (!FROGR_IS_PICTURE (picture))
    return FALSE;

  markup = self->tooltip_func (picture, self->tooltip_data);
  if (!markup)
    return FALSE;

  gtk_tooltip_set_markup (tooltip, markup);
  return TRUE;
}

static void
_on_icon_view_selection_changed (GtkWidget *icon_view, gpointer data)
{
  g_signal_emit (FROGR_PICTURE_GRID (data), signals[SELECTION_CHANGED], 0);
}

static void
_on_icon_view_drag_data_received (GtkWidget *widget,
                                  GdkDragContext *context,
                                  gint x, gint y,
                                  GtkSelectionData *selection_data,
                                  guint info, guint time,
                                  gpointer data)
{
  FrogrPictureGrid *self = FROGR_PICTURE_GRID (data);
  GdkAtom target;
  g_auto(GStrv) fileuris_array = NULL;

  /* Do nothing when the application is busy doing something else */
  if (self->locked)
    return;

  target = gtk_selection_data_get_target (selection_data);
  if (!gtk_targets_include_uri (&target, 1))
    return;

  fileuris_array = gtk_selection_data_get_uris (selection_data);
  if (fileuris_array && fileuris_array[0])
    g_signal_emit (self, signals[FILES_DROPPED], 0, fileuris_array);

  /* Finish drag and drop */
  gtk_drag_finish (context, TRUE, FALSE, time);
}

static void
_frogr_picture_grid_dispose (GObject *object)
{
  FrogrPictureGrid *self = FROGR_PICTURE_GRID (object);

  /* Clearing the store changes the selection, and nobody should be
     told about that at this point: the main view could be gone already */
  if (self->icon_view)
    {
      g_signal_handlers_disconnect_by_data (self->icon_view, self);
      self->icon_view = NULL;
    }

  if (self->list_store)
    {
      gtk_list_store_clear (self->list_store);
      g_clear_object (&self->list_store);
    }

  _clear_reference_path (self);

  G_OBJECT_CLASS (frogr_picture_grid_parent_class)->dispose (object);
}

static void
frogr_picture_grid_class_init (FrogrPictureGridClass *klass)
{
  GObjectClass *obj_class = G_OBJECT_CLASS (klass);

  obj_class->dispose = _frogr_picture_grid_dispose;

  signals[SELECTION_CHANGED] =
    g_signal_new ("selection-changed",
                  G_OBJECT_CLASS_TYPE (klass),
                  G_SIGNAL_RUN_LAST,
                  0, NULL, NULL, NULL,
                  G_TYPE_NONE, 0);

  signals[PICTURE_ACTIVATED] =
    g_signal_new ("picture-activated",
                  G_OBJECT_CLASS_TYPE (klass),
                  G_SIGNAL_RUN_LAST,
                  0, NULL, NULL, NULL,
                  G_TYPE_NONE, 0);

  signals[FILES_DROPPED] =
    g_signal_new ("files-dropped",
                  G_OBJECT_CLASS_TYPE (klass),
                  G_SIGNAL_RUN_LAST,
                  0, NULL, NULL, NULL,
                  G_TYPE_NONE, 1, G_TYPE_STRV);
}

static void
frogr_picture_grid_init (FrogrPictureGrid *self)
{
  GtkWidget *scrolled_window = NULL;
  GtkIconView *icon_view = NULL;

  self->list_store = gtk_list_store_new (N_COLS, GDK_TYPE_PIXBUF, G_TYPE_OBJECT);

  self->icon_view = gtk_icon_view_new_with_model (GTK_TREE_MODEL (self->list_store));
  icon_view = GTK_ICON_VIEW (self->icon_view);
  gtk_icon_view_set_pixbuf_column (icon_view, PIXBUF_COL);
  gtk_icon_view_set_selection_mode (icon_view, GTK_SELECTION_MULTIPLE);
  gtk_icon_view_set_columns (icon_view, -1);
  gtk_icon_view_set_item_width (icon_view, IV_THUMB_WIDTH + IV_THUMB_PADDING);
  gtk_icon_view_set_item_padding (icon_view, IV_THUMB_PADDING);
  gtk_icon_view_set_column_spacing (icon_view, IV_THUMB_PADDING);
  gtk_icon_view_set_row_spacing (icon_view, IV_THUMB_PADDING);
  gtk_icon_view_set_margin (icon_view, 6);
  gtk_widget_set_has_tooltip (self->icon_view, TRUE);
  gtk_widget_set_can_focus (self->icon_view, TRUE);

  scrolled_window = gtk_scrolled_window_new (NULL, NULL);
  gtk_scrolled_window_set_shadow_type (GTK_SCROLLED_WINDOW (scrolled_window), GTK_SHADOW_ETCHED_IN);
  gtk_container_add (GTK_CONTAINER (scrolled_window), self->icon_view);
  gtk_container_add (GTK_CONTAINER (self), scrolled_window);
  gtk_widget_show_all (scrolled_window);

  /* Drag and drop of files from other applications */
  gtk_drag_dest_set (self->icon_view, GTK_DEST_DEFAULT_ALL, NULL, 0, GDK_ACTION_COPY);
  gtk_drag_dest_add_uri_targets (self->icon_view);

  g_signal_connect (G_OBJECT (self->icon_view), "drag-data-received",
                    G_CALLBACK (_on_icon_view_drag_data_received), self);

  g_signal_connect (G_OBJECT (self->icon_view), "button-press-event",
                    G_CALLBACK (_on_icon_view_button_press_event), self);

  g_signal_connect (G_OBJECT (self->icon_view), "key-press-event",
                    G_CALLBACK (_on_icon_view_key_press_event), self);

  g_signal_connect (G_OBJECT (self->icon_view), "query-tooltip",
                    G_CALLBACK (_on_icon_view_query_tooltip), self);

  g_signal_connect (G_OBJECT (self->icon_view), "selection-changed",
                    G_CALLBACK (_on_icon_view_selection_changed), self);
}


/* Public API */

GtkWidget *
frogr_picture_grid_new (void)
{
  return GTK_WIDGET (g_object_new (FROGR_TYPE_PICTURE_GRID, NULL));
}

void
frogr_picture_grid_set_context_menu (FrogrPictureGrid *self, GMenuModel *menu_model)
{
  g_return_if_fail (FROGR_IS_PICTURE_GRID (self));

  self->context_menu = gtk_popover_new_from_model (self->icon_view, menu_model);
  gtk_popover_set_position (GTK_POPOVER (self->context_menu), GTK_POS_BOTTOM);
}

void
frogr_picture_grid_set_tooltip_func (FrogrPictureGrid *self,
                                     FrogrPictureGridTooltipFunc func,
                                     gpointer data)
{
  g_return_if_fail (FROGR_IS_PICTURE_GRID (self));

  self->tooltip_func = func;
  self->tooltip_data = data;
}

void
frogr_picture_grid_set_locked (FrogrPictureGrid *self, gboolean locked)
{
  g_return_if_fail (FROGR_IS_PICTURE_GRID (self));
  self->locked = locked;
}

void
frogr_picture_grid_append (FrogrPictureGrid *self, FrogrPicture *picture)
{
  GtkTreeIter iter;

  g_return_if_fail (FROGR_IS_PICTURE_GRID (self));

  gtk_list_store_append (self->list_store, &iter);
  gtk_list_store_set (self->list_store, &iter,
                      PIXBUF_COL, frogr_picture_get_pixbuf (picture),
                      FPICTURE_COL, picture,
                      -1);
}

void
frogr_picture_grid_remove (FrogrPictureGrid *self, FrogrPicture *picture)
{
  GtkTreeIter iter;

  g_return_if_fail (FROGR_IS_PICTURE_GRID (self));

  if (_get_iter_for_picture (self, picture, &iter))
    gtk_list_store_remove (self->list_store, &iter);

  /* Positions changed, so the reference for ranges is not valid anymore */
  _clear_reference_path (self);
}

void
frogr_picture_grid_reorder (FrogrPictureGrid *self, GSList *pictures)
{
  GtkTreeModel *model = NULL;
  GtkTreeIter iter;
  g_autofree gint *new_order = NULL;
  gint n_pictures = 0;
  gint current_pos = 0;

  g_return_if_fail (FROGR_IS_PICTURE_GRID (self));

  model = GTK_TREE_MODEL (self->list_store);
  n_pictures = gtk_tree_model_iter_n_children (model, NULL);
  if (n_pictures != (gint) g_slist_length (pictures))
    return;

  /* Build the new_order array, mapping the new positions to the old ones */
  new_order = g_new0 (gint, n_pictures);
  if (gtk_tree_model_get_iter_first (model, &iter))
    {
      do
        {
          g_autoptr(FrogrPicture) picture = NULL;
          gint new_pos;

          gtk_tree_model_get (model, &iter, FPICTURE_COL, &picture, -1);
          new_pos = g_slist_index (pictures, picture);
          if (new_pos < 0)
            return;

          new_order[new_pos] = current_pos++;
        }
      while (gtk_tree_model_iter_next (model, &iter));
    }

  gtk_list_store_reorder (self->list_store, new_order);

  /* Positions changed, so the reference for ranges is not valid anymore */
  _clear_reference_path (self);
}

GSList *
frogr_picture_grid_get_selected (FrogrPictureGrid *self)
{
  GSList *pictures = NULL;
  GList *selected_items = NULL;
  GList *item = NULL;

  g_return_val_if_fail (FROGR_IS_PICTURE_GRID (self), NULL);

  selected_items = gtk_icon_view_get_selected_items (GTK_ICON_VIEW (self->icon_view));
  for (item = selected_items; item; item = g_list_next (item))
    {
      FrogrPicture *picture = NULL;
      GtkTreeIter iter;

      gtk_tree_model_get_iter (GTK_TREE_MODEL (self->list_store), &iter, item->data);
      gtk_tree_model_get (GTK_TREE_MODEL (self->list_store), &iter, FPICTURE_COL, &picture, -1);
      pictures = g_slist_prepend (pictures, picture);
    }
  g_list_free_full (selected_items, (GDestroyNotify) gtk_tree_path_free);

  return pictures;
}

gint
frogr_picture_grid_get_n_selected (FrogrPictureGrid *self)
{
  GList *selected_items = NULL;
  gint n_selected = 0;

  g_return_val_if_fail (FROGR_IS_PICTURE_GRID (self), 0);

  selected_items = gtk_icon_view_get_selected_items (GTK_ICON_VIEW (self->icon_view));
  n_selected = g_list_length (selected_items);
  g_list_free_full (selected_items, (GDestroyNotify) gtk_tree_path_free);

  return n_selected;
}

void
frogr_picture_grid_unselect_all (FrogrPictureGrid *self)
{
  g_return_if_fail (FROGR_IS_PICTURE_GRID (self));

  gtk_icon_view_unselect_all (GTK_ICON_VIEW (self->icon_view));
  _clear_reference_path (self);
}
