/*
 * frogr-live-entry.c -- frogr 'live' entry (autocompletion enabled, GTK 4)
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
 * GtkEntryCompletion is deprecated in GTK 4, so this shows a popover
 * with the tags matching the word being typed, below the entry, which
 * can be chosen with the mouse or the keyboard (Up, Down, Enter).
 */

#include "frogr-live-entry.h"

#include <config.h>

#define MAX_POPOVER_HEIGHT 200

struct _FrogrLiveEntry {
  GtkEntry parent;

  GtkStringList *entries;
  GtkFilterListModel *matches;
  GtkSingleSelection *selection;
  GtkWidget *popover;
  GtkWidget *list_view;

  gchar *current_word;
  gboolean auto_completion;
  gboolean completing;
};

G_DEFINE_TYPE (FrogrLiveEntry, frogr_live_entry, GTK_TYPE_ENTRY)


/* Private API */

/* Returns the (lowercase) word being typed, or NULL if the cursor is not
   at the end of the text (we only complete the last word) */
static gchar *
_get_current_word (FrogrLiveEntry *self)
{
  const gchar *text = NULL;
  const gchar *word = NULL;
  gint cursor_pos = 0;

  text = gtk_editable_get_text (GTK_EDITABLE (self));
  cursor_pos = gtk_editable_get_position (GTK_EDITABLE (self));
  if (cursor_pos < g_utf8_strlen (text, -1))
    return NULL;

  word = g_strrstr (text, " ");
  word = word ? word + 1 : text;

  return word[0] != '\0' ? g_utf8_strdown (word, -1) : NULL;
}

static gboolean
_entry_matches_current_word (gpointer item, gpointer data)
{
  FrogrLiveEntry *self = FROGR_LIVE_ENTRY (data);
  const gchar *entry = NULL;
  g_autofree gchar *lc_entry = NULL;

  if (!self->current_word)
    return FALSE;

  entry = gtk_string_object_get_string (GTK_STRING_OBJECT (item));
  lc_entry = g_utf8_strdown (entry, -1);

  /* Don't offer what was already completely typed */
  return g_str_has_prefix (lc_entry, self->current_word)
    && !g_str_equal (lc_entry, self->current_word);
}

static void
_complete_current_word (FrogrLiveEntry *self, const gchar *completion)
{
  g_autofree gchar *base_text = NULL;
  g_autofree gchar *new_text = NULL;
  const gchar *text = NULL;
  const gchar *word = NULL;

  text = gtk_editable_get_text (GTK_EDITABLE (self));
  word = g_strrstr (text, " ");
  word = word ? word + 1 : text;

  base_text = g_strndup (text, word - text);
  new_text = g_strdup_printf ("%s%s ", base_text, completion);

  self->completing = TRUE;
  gtk_editable_set_text (GTK_EDITABLE (self), new_text);
  gtk_editable_set_position (GTK_EDITABLE (self), -1);
  self->completing = FALSE;

  gtk_popover_popdown (GTK_POPOVER (self->popover));
}

static void
_complete_with_selected (FrogrLiveEntry *self)
{
  GtkStringObject *item = NULL;

  item = gtk_single_selection_get_selected_item (self->selection);
  if (item)
    _complete_current_word (self, gtk_string_object_get_string (item));
}

static void
_update_popover (FrogrLiveEntry *self)
{
  GtkFilter *filter = NULL;

  g_free (self->current_word);
  self->current_word = self->auto_completion ? _get_current_word (self) : NULL;

  filter = gtk_filter_list_model_get_filter (self->matches);
  gtk_filter_changed (filter, GTK_FILTER_CHANGE_DIFFERENT);

  if (self->current_word && g_list_model_get_n_items (G_LIST_MODEL (self->matches)) > 0)
    {
      gtk_single_selection_set_selected (self->selection, GTK_INVALID_LIST_POSITION);
      gtk_widget_set_size_request (self->popover, gtk_widget_get_width (GTK_WIDGET (self)), -1);
      gtk_popover_popup (GTK_POPOVER (self->popover));
    }
  else
    gtk_popover_popdown (GTK_POPOVER (self->popover));
}

static void
_on_text_changed (GtkEditable *editable, gpointer data)
{
  FrogrLiveEntry *self = FROGR_LIVE_ENTRY (data);

  /* Only offer completions while the user is typing (the text inside
     the entry is in the GtkText it delegates its GtkEditable to) */
  if (!self->completing && gtk_widget_has_focus (GTK_WIDGET (gtk_editable_get_delegate (editable))))
    _update_popover (self);
}

static void
_move_selection (FrogrLiveEntry *self, gint delta)
{
  guint n_items = g_list_model_get_n_items (G_LIST_MODEL (self->matches));
  guint selected = gtk_single_selection_get_selected (self->selection);
  guint new_selected;

  if (n_items == 0)
    return;

  if (selected == GTK_INVALID_LIST_POSITION)
    new_selected = delta > 0 ? 0 : n_items - 1;
  else
    new_selected = (selected + n_items + delta) % n_items;

  gtk_single_selection_set_selected (self->selection, new_selected);
  gtk_list_view_scroll_to (GTK_LIST_VIEW (self->list_view), new_selected, GTK_LIST_SCROLL_NONE, NULL);
}

static gboolean
_on_key_pressed (GtkEventControllerKey *controller, guint keyval,
                 guint keycode, GdkModifierType state, gpointer data)
{
  FrogrLiveEntry *self = FROGR_LIVE_ENTRY (data);

  if (!gtk_widget_get_visible (self->popover))
    return FALSE;

  switch (keyval)
    {
    case GDK_KEY_Down:
    case GDK_KEY_KP_Down:
      _move_selection (self, 1);
      return TRUE;

    case GDK_KEY_Up:
    case GDK_KEY_KP_Up:
      _move_selection (self, -1);
      return TRUE;

    case GDK_KEY_Return:
    case GDK_KEY_KP_Enter:
    case GDK_KEY_Tab:
      if (gtk_single_selection_get_selected (self->selection) == GTK_INVALID_LIST_POSITION)
        return FALSE;
      _complete_with_selected (self);
      return TRUE;

    case GDK_KEY_Escape:
      gtk_popover_popdown (GTK_POPOVER (self->popover));
      return TRUE;

    default:
      return FALSE;
    }
}

static void
_on_focus_leave (GtkEventControllerFocus *controller, gpointer data)
{
  FrogrLiveEntry *self = FROGR_LIVE_ENTRY (data);
  gtk_popover_popdown (GTK_POPOVER (self->popover));
}

static void
_on_list_view_activate (GtkListView *list_view, guint position, gpointer data)
{
  FrogrLiveEntry *self = FROGR_LIVE_ENTRY (data);

  gtk_single_selection_set_selected (self->selection, position);
  _complete_with_selected (self);
}

static void
_on_row_pressed (GtkGestureClick *gesture, gint n_press, gdouble x, gdouble y, gpointer data)
{
  /* Handle clicks on suggestions here instead of relying on the list
     view's own activation, which misses quick clicks in popovers */
  gtk_gesture_set_state (GTK_GESTURE (gesture), GTK_EVENT_SEQUENCE_CLAIMED);
}

static void
_on_row_released (GtkGestureClick *gesture, gint n_press, gdouble x, gdouble y, gpointer data)
{
  GtkListItem *list_item = GTK_LIST_ITEM (data);
  FrogrLiveEntry *self = g_object_get_data (G_OBJECT (gesture), "live-entry");
  guint position = gtk_list_item_get_position (list_item);

  if (position == GTK_INVALID_LIST_POSITION)
    return;

  gtk_single_selection_set_selected (self->selection, position);
  _complete_with_selected (self);
}

static void
_on_row_setup (GtkSignalListItemFactory *factory, GtkListItem *list_item, gpointer data)
{
  GtkWidget *label = gtk_label_new (NULL);
  GtkGesture *gesture = gtk_gesture_click_new ();

  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
  g_object_set_data (G_OBJECT (gesture), "live-entry", data);
  g_signal_connect (gesture, "pressed", G_CALLBACK (_on_row_pressed), list_item);
  g_signal_connect (gesture, "released", G_CALLBACK (_on_row_released), list_item);
  gtk_widget_add_controller (label, GTK_EVENT_CONTROLLER (gesture));
  gtk_list_item_set_child (list_item, label);
}

static void
_on_row_bind (GtkSignalListItemFactory *factory, GtkListItem *list_item, gpointer data)
{
  GtkStringObject *item = GTK_STRING_OBJECT (gtk_list_item_get_item (list_item));
  gtk_label_set_text (GTK_LABEL (gtk_list_item_get_child (list_item)),
                      gtk_string_object_get_string (item));
}

static void
_frogr_live_entry_size_allocate (GtkWidget *widget, gint width, gint height, gint baseline)
{
  FrogrLiveEntry *self = FROGR_LIVE_ENTRY (widget);

  GTK_WIDGET_CLASS (frogr_live_entry_parent_class)->size_allocate (widget, width, height, baseline);

  /* Popovers need their parent to place them on every allocation */
  if (self->popover)
    gtk_popover_present (GTK_POPOVER (self->popover));
}

static void
_frogr_live_entry_dispose (GObject *object)
{
  FrogrLiveEntry *self = FROGR_LIVE_ENTRY (object);

  g_clear_pointer (&self->popover, gtk_widget_unparent);
  g_clear_object (&self->selection);
  g_clear_object (&self->matches);
  g_clear_object (&self->entries);

  G_OBJECT_CLASS(frogr_live_entry_parent_class)->dispose (object);
}

static void
_frogr_live_entry_finalize (GObject *object)
{
  FrogrLiveEntry *self = FROGR_LIVE_ENTRY (object);

  g_free (self->current_word);

  G_OBJECT_CLASS(frogr_live_entry_parent_class)->finalize (object);
}

static void
frogr_live_entry_class_init (FrogrLiveEntryClass *klass)
{
  GObjectClass *obj_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  obj_class->dispose = _frogr_live_entry_dispose;
  obj_class->finalize = _frogr_live_entry_finalize;

  widget_class->size_allocate = _frogr_live_entry_size_allocate;
}

static void
frogr_live_entry_init (FrogrLiveEntry *self)
{
  GtkListItemFactory *factory = NULL;
  GtkEventController *controller = NULL;
  GtkWidget *scrolled_window = NULL;

  self->entries = gtk_string_list_new (NULL);
  self->matches = gtk_filter_list_model_new (G_LIST_MODEL (g_object_ref (self->entries)),
                                             GTK_FILTER (gtk_custom_filter_new (_entry_matches_current_word,
                                                                                self, NULL)));
  self->selection = gtk_single_selection_new (G_LIST_MODEL (g_object_ref (self->matches)));
  gtk_single_selection_set_autoselect (self->selection, FALSE);
  gtk_single_selection_set_can_unselect (self->selection, TRUE);

  factory = gtk_signal_list_item_factory_new ();
  g_signal_connect (factory, "setup", G_CALLBACK (_on_row_setup), self);
  g_signal_connect (factory, "bind", G_CALLBACK (_on_row_bind), self);

  self->list_view = gtk_list_view_new (GTK_SELECTION_MODEL (g_object_ref (self->selection)), factory);
  gtk_list_view_set_single_click_activate (GTK_LIST_VIEW (self->list_view), TRUE);
  /* Keep the focus in the entry, so that the user can keep typing */
  gtk_widget_set_can_focus (self->list_view, FALSE);
  g_signal_connect (self->list_view, "activate", G_CALLBACK (_on_list_view_activate), self);

  scrolled_window = gtk_scrolled_window_new ();
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled_window),
                                  GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_propagate_natural_height (GTK_SCROLLED_WINDOW (scrolled_window), TRUE);
  gtk_scrolled_window_set_max_content_height (GTK_SCROLLED_WINDOW (scrolled_window), MAX_POPOVER_HEIGHT);
  gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (scrolled_window), self->list_view);

  /* Not modal, so that the user can keep typing while it's shown */
  self->popover = gtk_popover_new ();
  gtk_popover_set_autohide (GTK_POPOVER (self->popover), FALSE);
  gtk_popover_set_has_arrow (GTK_POPOVER (self->popover), FALSE);
  gtk_popover_set_position (GTK_POPOVER (self->popover), GTK_POS_BOTTOM);
  gtk_widget_set_halign (self->popover, GTK_ALIGN_START);
  gtk_popover_set_child (GTK_POPOVER (self->popover), scrolled_window);
  gtk_widget_set_parent (self->popover, GTK_WIDGET (self));

  g_signal_connect (self, "changed", G_CALLBACK (_on_text_changed), self);

  /* Handle the keys before the entry does, while the popover is shown */
  controller = gtk_event_controller_key_new ();
  gtk_event_controller_set_propagation_phase (controller, GTK_PHASE_CAPTURE);
  g_signal_connect (controller, "key-pressed", G_CALLBACK (_on_key_pressed), self);
  gtk_widget_add_controller (GTK_WIDGET (self), controller);

  controller = gtk_event_controller_focus_new ();
  g_signal_connect (controller, "leave", G_CALLBACK (_on_focus_leave), self);
  gtk_widget_add_controller (GTK_WIDGET (self), controller);
}


/* Public API */

GtkWidget *
frogr_live_entry_new (void)
{
  return GTK_WIDGET (g_object_new (FROGR_TYPE_LIVE_ENTRY, NULL));
}

void
frogr_live_entry_set_auto_completion (FrogrLiveEntry *self, const GSList *data)
{
  const GSList *item = NULL;
  guint n_entries;

  g_return_if_fail (FROGR_IS_LIVE_ENTRY (self));

  self->auto_completion = data ? TRUE : FALSE;

  /* Replace the list of entries with the data passed */
  n_entries = g_list_model_get_n_items (G_LIST_MODEL (self->entries));
  gtk_string_list_splice (self->entries, 0, n_entries, NULL);
  for (item = data; item; item = g_slist_next (item))
    gtk_string_list_append (self->entries, (const gchar *) item->data);
}
