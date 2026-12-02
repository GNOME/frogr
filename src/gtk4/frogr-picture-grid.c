/*
 * frogr-picture-grid.c -- Grid of thumbnails for the pictures loaded (GTK 4)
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

#include "frogr-picture-grid.h"

#include "frogr-global-defs.h"

#include <config.h>

/* Key to find the GtkListItem a thumbnail is bound to */
#define LIST_ITEM_KEY "frogr-list-item"

/* Key to cache the texture for the thumbnail of a picture */
#define TEXTURE_KEY "frogr-thumbnail-texture"

struct _FrogrPictureGrid {
  GtkWidget parent;

  GtkWidget *scrolled_window;
  GtkWidget *grid_view;
  GListStore *store;
  GtkSelectionModel *selection;
  GtkWidget *context_menu;

  FrogrPictureGridTooltipFunc tooltip_func;
  gpointer tooltip_data;

  gboolean locked;
};

G_DEFINE_TYPE (FrogrPictureGrid, frogr_picture_grid, GTK_TYPE_WIDGET)

/* Signals */
enum {
  SELECTION_CHANGED,
  PICTURE_ACTIVATED,
  FILES_DROPPED,
  N_SIGNALS
};

static guint signals[N_SIGNALS] = { 0 };


/* Private API */

static GdkTexture *
_get_texture_for_picture (FrogrPicture *picture)
{
  GdkTexture *texture = NULL;
  GdkPixbuf *pixbuf = NULL;
  g_autoptr(GBytes) bytes = NULL;

  texture = g_object_get_data (G_OBJECT (picture), TEXTURE_KEY);
  if (texture)
    return texture;

  pixbuf = frogr_picture_get_pixbuf (picture);
  if (!pixbuf)
    return NULL;

  bytes = gdk_pixbuf_read_pixel_bytes (pixbuf);
  texture = gdk_memory_texture_new (gdk_pixbuf_get_width (pixbuf),
                                    gdk_pixbuf_get_height (pixbuf),
                                    gdk_pixbuf_get_has_alpha (pixbuf)
                                    ? GDK_MEMORY_R8G8B8A8 : GDK_MEMORY_R8G8B8,
                                    bytes, gdk_pixbuf_get_rowstride (pixbuf));

  g_object_set_data_full (G_OBJECT (picture), TEXTURE_KEY, texture, g_object_unref);
  return texture;
}

static gboolean
_has_pictures (FrogrPictureGrid *self)
{
  return g_list_model_get_n_items (G_LIST_MODEL (self->store)) > 0;
}

/* Returns the thumbnail widget at the given point of the grid view, if any */
static GtkWidget *
_get_thumbnail_at (FrogrPictureGrid *self, gdouble x, gdouble y)
{
  GtkWidget *widget = NULL;

  widget = gtk_widget_pick (self->grid_view, x, y, GTK_PICK_DEFAULT);
  while (widget && widget != self->grid_view)
    {
      if (g_object_get_data (G_OBJECT (widget), LIST_ITEM_KEY))
        return widget;
      widget = gtk_widget_get_parent (widget);
    }

  return NULL;
}

/* Returns the thumbnail widget for the given position, if it exists */
static GtkWidget *
_get_thumbnail_for_position (FrogrPictureGrid *self, guint position)
{
  GtkWidget *child = NULL;

  for (child = gtk_widget_get_first_child (self->grid_view);
       child;
       child = gtk_widget_get_next_sibling (child))
    {
      GtkWidget *thumbnail = gtk_widget_get_first_child (child);
      GtkListItem *list_item = NULL;

      if (!thumbnail)
        continue;

      list_item = g_object_get_data (G_OBJECT (thumbnail), LIST_ITEM_KEY);
      if (list_item && gtk_list_item_get_position (list_item) == position)
        return thumbnail;
    }

  return NULL;
}

static void
_show_context_menu (FrogrPictureGrid *self, GtkWidget *relative_to, gdouble x, gdouble y)
{
  graphene_point_t point = GRAPHENE_POINT_INIT (x, y);
  GdkRectangle rect;

  if (!self->context_menu)
    return;

  if (!gtk_widget_compute_point (relative_to, GTK_WIDGET (self), &point, &point))
    return;

  rect.x = point.x;
  rect.y = point.y;
  rect.width = 1;
  rect.height = 1;

  gtk_popover_set_pointing_to (GTK_POPOVER (self->context_menu), &rect);
  gtk_popover_popup (GTK_POPOVER (self->context_menu));
}

static void
_on_thumbnail_setup (GtkSignalListItemFactory *factory, GtkListItem *list_item, gpointer data)
{
  GtkWidget *thumbnail = NULL;

  thumbnail = gtk_picture_new ();
  gtk_picture_set_content_fit (GTK_PICTURE (thumbnail), GTK_CONTENT_FIT_SCALE_DOWN);
  gtk_widget_set_size_request (thumbnail, IV_THUMB_WIDTH, IV_THUMB_HEIGHT);
  gtk_widget_set_margin_start (thumbnail, IV_THUMB_PADDING);
  gtk_widget_set_margin_end (thumbnail, IV_THUMB_PADDING);
  gtk_widget_set_margin_top (thumbnail, IV_THUMB_PADDING);
  gtk_widget_set_margin_bottom (thumbnail, IV_THUMB_PADDING);

  g_object_set_data (G_OBJECT (thumbnail), LIST_ITEM_KEY, list_item);
  gtk_list_item_set_child (list_item, thumbnail);
}

static void
_on_thumbnail_bind (GtkSignalListItemFactory *factory, GtkListItem *list_item, gpointer data)
{
  FrogrPicture *picture = FROGR_PICTURE (gtk_list_item_get_item (list_item));
  GtkWidget *thumbnail = gtk_list_item_get_child (list_item);

  gtk_picture_set_paintable (GTK_PICTURE (thumbnail), GDK_PAINTABLE (_get_texture_for_picture (picture)));
  gtk_accessible_update_property (GTK_ACCESSIBLE (thumbnail),
                                  GTK_ACCESSIBLE_PROPERTY_LABEL, frogr_picture_get_title (picture),
                                  -1);
}

static void
_on_thumbnail_unbind (GtkSignalListItemFactory *factory, GtkListItem *list_item, gpointer data)
{
  gtk_picture_set_paintable (GTK_PICTURE (gtk_list_item_get_child (list_item)), NULL);
}

static gboolean
_on_thumbnail_query_tooltip (GtkWidget *widget, gint x, gint y,
                             gboolean keyboard_mode, GtkTooltip *tooltip,
                             gpointer data)
{
  FrogrPictureGrid *self = FROGR_PICTURE_GRID (data);
  GtkListItem *list_item = NULL;
  FrogrPicture *picture = NULL;
  g_autofree gchar *markup = NULL;
  GtkWidget *thumbnail = NULL;

  /* No tooltips in keyboard mode... yet */
  if (keyboard_mode || !self->tooltip_func)
    return FALSE;

  thumbnail = _get_thumbnail_at (self, x, y);
  if (!thumbnail)
    return FALSE;

  list_item = g_object_get_data (G_OBJECT (thumbnail), LIST_ITEM_KEY);
  picture = FROGR_PICTURE (gtk_list_item_get_item (list_item));
  if (!picture)
    return FALSE;

  markup = self->tooltip_func (picture, self->tooltip_data);
  if (!markup)
    return FALSE;

  gtk_tooltip_set_markup (tooltip, markup);
  return TRUE;
}

static void
_on_grid_view_activate (GtkGridView *grid_view, guint position, gpointer data)
{
  FrogrPictureGrid *self = FROGR_PICTURE_GRID (data);

  if (self->locked)
    return;

  /* Make sure the activated picture is selected, as with a single click */
  if (!gtk_selection_model_is_selected (self->selection, position))
    gtk_selection_model_select_item (self->selection, position, TRUE);

  g_signal_emit (self, signals[PICTURE_ACTIVATED], 0);
}

static void
_on_primary_button_pressed (GtkGestureClick *gesture, gint n_press,
                            gdouble x, gdouble y, gpointer data)
{
  FrogrPictureGrid *self = FROGR_PICTURE_GRID (data);
  GdkModifierType state;

  /* Clicking outside of any picture, without modifiers, clears the selection */
  state = gtk_event_controller_get_current_event_state (GTK_EVENT_CONTROLLER (gesture));
  if (!_get_thumbnail_at (self, x, y) && !(state & (GDK_CONTROL_MASK | GDK_SHIFT_MASK)))
    frogr_picture_grid_unselect_all (self);
}

static void
_on_secondary_button_pressed (GtkGestureClick *gesture, gint n_press,
                              gdouble x, gdouble y, gpointer data)
{
  FrogrPictureGrid *self = FROGR_PICTURE_GRID (data);
  GtkWidget *thumbnail = NULL;
  GtkListItem *list_item = NULL;
  guint position;

  thumbnail = _get_thumbnail_at (self, x, y);
  if (!thumbnail)
    return;

  gtk_gesture_set_state (GTK_GESTURE (gesture), GTK_EVENT_SEQUENCE_CLAIMED);

  /* Clicking on a picture that is not selected selects just that one,
     otherwise the menu applies to the pictures already selected */
  list_item = g_object_get_data (G_OBJECT (thumbnail), LIST_ITEM_KEY);
  position = gtk_list_item_get_position (list_item);
  if (!gtk_selection_model_is_selected (self->selection, position))
    gtk_selection_model_select_item (self->selection, position, TRUE);

  _show_context_menu (self, self->grid_view, x, y);
}

static gboolean
_on_key_pressed_while_locked (GtkEventControllerKey *controller, guint keyval, guint keycode,
                              GdkModifierType state, gpointer data)
{
  FrogrPictureGrid *self = FROGR_PICTURE_GRID (data);

  /* The grid might still have the focus while locked: ignore the keys
     that would change the selection or show the context menu */
  return self->locked;
}

static gboolean
_on_context_menu_key_pressed (GtkWidget *widget, GVariant *args, gpointer data)
{
  FrogrPictureGrid *self = FROGR_PICTURE_GRID (data);
  g_autoptr(GtkBitset) selected = NULL;
  GtkWidget *thumbnail = NULL;
  graphene_rect_t bounds;

  if (self->locked)
    return TRUE;

  selected = gtk_selection_model_get_selection (self->selection);
  if (gtk_bitset_is_empty (selected))
    return FALSE;

  /* Point to the first selected picture (or the grid, if not visible) */
  thumbnail = _get_thumbnail_for_position (self, gtk_bitset_get_minimum (selected));
  if (thumbnail && gtk_widget_compute_bounds (thumbnail, thumbnail, &bounds))
    _show_context_menu (self, thumbnail, bounds.size.width / 2, bounds.size.height / 2);
  else
    _show_context_menu (self, self->grid_view,
                        gtk_widget_get_width (self->grid_view) / 2,
                        gtk_widget_get_height (self->grid_view) / 2);

  return TRUE;
}

static void
_on_selection_changed (GtkSelectionModel *model, guint position, guint n_items, gpointer data)
{
  g_signal_emit (FROGR_PICTURE_GRID (data), signals[SELECTION_CHANGED], 0);
}

static gboolean
_on_drop (GtkDropTarget *target, const GValue *value, gdouble x, gdouble y, gpointer data)
{
  FrogrPictureGrid *self = FROGR_PICTURE_GRID (data);
  g_autoptr(GStrvBuilder) builder = NULL;
  g_auto(GStrv) fileuris = NULL;
  GSList *files = NULL;
  GSList *item = NULL;

  /* Do nothing when the application is busy doing something else */
  if (self->locked || !G_VALUE_HOLDS (value, GDK_TYPE_FILE_LIST))
    return FALSE;

  builder = g_strv_builder_new ();
  files = g_value_get_boxed (value);
  for (item = files; item; item = g_slist_next (item))
    g_strv_builder_take (builder, g_file_get_uri (G_FILE (item->data)));

  fileuris = g_strv_builder_end (builder);
  if (!fileuris[0])
    return FALSE;

  g_signal_emit (self, signals[FILES_DROPPED], 0, fileuris);
  return TRUE;
}

static void
_frogr_picture_grid_dispose (GObject *object)
{
  FrogrPictureGrid *self = FROGR_PICTURE_GRID (object);

  g_clear_pointer (&self->context_menu, gtk_widget_unparent);
  g_clear_pointer (&self->scrolled_window, gtk_widget_unparent);
  g_clear_object (&self->selection);
  g_clear_object (&self->store);

  G_OBJECT_CLASS (frogr_picture_grid_parent_class)->dispose (object);
}

static void
frogr_picture_grid_class_init (FrogrPictureGridClass *klass)
{
  GObjectClass *obj_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  obj_class->dispose = _frogr_picture_grid_dispose;

  gtk_widget_class_set_layout_manager_type (widget_class, GTK_TYPE_BIN_LAYOUT);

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
  GtkListItemFactory *factory = NULL;
  GtkGesture *gesture = NULL;
  GtkEventController *controller = NULL;
  GtkDropTarget *drop_target = NULL;

  self->store = g_list_store_new (FROGR_TYPE_PICTURE);
  self->selection = GTK_SELECTION_MODEL (gtk_multi_selection_new (G_LIST_MODEL (g_object_ref (self->store))));
  g_signal_connect (self->selection, "selection-changed",
                    G_CALLBACK (_on_selection_changed), self);

  factory = gtk_signal_list_item_factory_new ();
  g_signal_connect (factory, "setup", G_CALLBACK (_on_thumbnail_setup), self);
  g_signal_connect (factory, "bind", G_CALLBACK (_on_thumbnail_bind), self);
  g_signal_connect (factory, "unbind", G_CALLBACK (_on_thumbnail_unbind), self);

  self->grid_view = gtk_grid_view_new (GTK_SELECTION_MODEL (g_object_ref (self->selection)), factory);
  gtk_grid_view_set_max_columns (GTK_GRID_VIEW (self->grid_view), 64);
  gtk_grid_view_set_enable_rubberband (GTK_GRID_VIEW (self->grid_view), TRUE);
  gtk_widget_set_has_tooltip (self->grid_view, TRUE);
  g_signal_connect (self->grid_view, "activate", G_CALLBACK (_on_grid_view_activate), self);
  g_signal_connect (self->grid_view, "query-tooltip", G_CALLBACK (_on_thumbnail_query_tooltip), self);

  /* Clicking on empty space deselects everything */
  gesture = gtk_gesture_click_new ();
  gtk_gesture_single_set_button (GTK_GESTURE_SINGLE (gesture), GDK_BUTTON_PRIMARY);
  g_signal_connect (gesture, "pressed", G_CALLBACK (_on_primary_button_pressed), self);
  gtk_widget_add_controller (self->grid_view, GTK_EVENT_CONTROLLER (gesture));

  /* Context menu, with the secondary button or the keyboard */
  gesture = gtk_gesture_click_new ();
  gtk_gesture_single_set_button (GTK_GESTURE_SINGLE (gesture), GDK_BUTTON_SECONDARY);
  gtk_event_controller_set_propagation_phase (GTK_EVENT_CONTROLLER (gesture), GTK_PHASE_CAPTURE);
  g_signal_connect (gesture, "pressed", G_CALLBACK (_on_secondary_button_pressed), self);
  gtk_widget_add_controller (self->grid_view, GTK_EVENT_CONTROLLER (gesture));

  controller = gtk_shortcut_controller_new ();
  gtk_shortcut_controller_add_shortcut (GTK_SHORTCUT_CONTROLLER (controller),
                                        gtk_shortcut_new (gtk_alternative_trigger_new (gtk_keyval_trigger_new (GDK_KEY_Menu, 0),
                                                                                       gtk_keyval_trigger_new (GDK_KEY_F10, GDK_SHIFT_MASK)),
                                                          gtk_callback_action_new (_on_context_menu_key_pressed, self, NULL)));
  gtk_widget_add_controller (self->grid_view, controller);

  controller = gtk_event_controller_key_new ();
  gtk_event_controller_set_propagation_phase (controller, GTK_PHASE_CAPTURE);
  g_signal_connect (controller, "key-pressed", G_CALLBACK (_on_key_pressed_while_locked), self);
  gtk_widget_add_controller (self->grid_view, controller);

  self->scrolled_window = gtk_scrolled_window_new ();
  gtk_scrolled_window_set_has_frame (GTK_SCROLLED_WINDOW (self->scrolled_window), TRUE);
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (self->scrolled_window),
                                  GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (self->scrolled_window), self->grid_view);
  gtk_widget_set_parent (self->scrolled_window, GTK_WIDGET (self));

  /* Drag and drop of files from other applications */
  drop_target = gtk_drop_target_new (GDK_TYPE_FILE_LIST, GDK_ACTION_COPY);
  g_signal_connect (drop_target, "drop", G_CALLBACK (_on_drop), self);
  gtk_widget_add_controller (GTK_WIDGET (self), GTK_EVENT_CONTROLLER (drop_target));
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

  g_clear_pointer (&self->context_menu, gtk_widget_unparent);

  self->context_menu = gtk_popover_menu_new_from_model (menu_model);
  gtk_popover_set_position (GTK_POPOVER (self->context_menu), GTK_POS_BOTTOM);
  gtk_popover_set_has_arrow (GTK_POPOVER (self->context_menu), FALSE);
  gtk_widget_set_halign (self->context_menu, GTK_ALIGN_START);
  gtk_widget_set_parent (self->context_menu, GTK_WIDGET (self));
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

  /* Ignore any input on the pictures, without dimming them */
  self->locked = locked;
  gtk_widget_set_can_target (self->grid_view, !locked);
  gtk_widget_set_focusable (self->grid_view, !locked);
}

void
frogr_picture_grid_append (FrogrPictureGrid *self, FrogrPicture *picture)
{
  g_return_if_fail (FROGR_IS_PICTURE_GRID (self));
  g_list_store_append (self->store, picture);
}

void
frogr_picture_grid_remove (FrogrPictureGrid *self, FrogrPicture *picture)
{
  guint position;

  g_return_if_fail (FROGR_IS_PICTURE_GRID (self));

  if (g_list_store_find (self->store, picture, &position))
    g_list_store_remove (self->store, position);
}

void
frogr_picture_grid_reorder (FrogrPictureGrid *self, GSList *pictures)
{
  g_autoptr(GPtrArray) new_order = NULL;
  g_autoptr(GSList) selected = NULL;
  GSList *item = NULL;
  guint n_pictures;

  g_return_if_fail (FROGR_IS_PICTURE_GRID (self));

  n_pictures = g_list_model_get_n_items (G_LIST_MODEL (self->store));
  if (n_pictures != g_slist_length (pictures))
    return;

  /* Replace the contents of the store, keeping the selection */
  selected = frogr_picture_grid_get_selected (self);

  new_order = g_ptr_array_new ();
  for (item = pictures; item; item = g_slist_next (item))
    g_ptr_array_add (new_order, item->data);

  g_list_store_splice (self->store, 0, n_pictures, new_order->pdata, new_order->len);

  for (item = selected; item; item = g_slist_next (item))
    {
      guint position;

      if (g_list_store_find (self->store, item->data, &position))
        gtk_selection_model_select_item (self->selection, position, FALSE);
      g_object_unref (item->data);
    }
}

GSList *
frogr_picture_grid_get_selected (FrogrPictureGrid *self)
{
  g_autoptr(GtkBitset) selected = NULL;
  GtkBitsetIter iter;
  GSList *pictures = NULL;
  guint position;

  g_return_val_if_fail (FROGR_IS_PICTURE_GRID (self), NULL);

  selected = gtk_selection_model_get_selection (self->selection);
  for (gboolean valid = gtk_bitset_iter_init_first (&iter, selected, &position);
       valid;
       valid = gtk_bitset_iter_next (&iter, &position))
    {
      pictures = g_slist_prepend (pictures, g_list_model_get_item (G_LIST_MODEL (self->store), position));
    }

  return g_slist_reverse (pictures);
}

gint
frogr_picture_grid_get_n_selected (FrogrPictureGrid *self)
{
  g_autoptr(GtkBitset) selected = NULL;

  g_return_val_if_fail (FROGR_IS_PICTURE_GRID (self), 0);

  selected = gtk_selection_model_get_selection (self->selection);
  return gtk_bitset_get_size (selected);
}

void
frogr_picture_grid_unselect_all (FrogrPictureGrid *self)
{
  g_return_if_fail (FROGR_IS_PICTURE_GRID (self));

  if (_has_pictures (self))
    gtk_selection_model_unselect_all (self->selection);
}
