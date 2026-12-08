/*
 * frogr-gtk-compat.c -- Helpers to build frogr with different GTK versions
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

#include "frogr-gtk-compat.h"

typedef struct {
  GCallback func;
  gpointer data;
  guint keyval;
} CallbackData;

static CallbackData *
_callback_data_new (GCallback func, gpointer data)
{
  CallbackData *callback_data = g_new0 (CallbackData, 1);
  callback_data->func = func;
  callback_data->data = data;
  return callback_data;
}

static void
_callback_data_free (gpointer data, GClosure *closure)
{
  g_free (data);
}

#if GTK_CHECK_VERSION (4, 0, 0)

/* GTK 4 does not provide a way to get the group of a check button, so
   keep track of the members of each group to emulate GTK 3's API */
#define RADIO_GROUP_KEY "frogr-radio-group"

typedef struct {
  GSList *members;
} RadioGroup;

static void
_radio_group_member_finalized (gpointer data, GObject *member)
{
  RadioGroup *group = data;

  group->members = g_slist_remove (group->members, member);
  if (!group->members)
    g_free (group);
}

static void
_drop_down_selected_cb (GObject *object, GParamSpec *pspec, gpointer data)
{
  CallbackData *callback_data = data;
  ((FrogrComboChangedFunc) callback_data->func) (GTK_WIDGET (object), callback_data->data);
}

static gboolean
_shortcut_activated_cb (GtkWidget *widget, GVariant *args, gpointer data)
{
  CallbackData *callback_data = data;

  ((FrogrShortcutFunc) callback_data->func) (widget, callback_data->data);
  return TRUE;
}

#else /* GTK 3 */

static void
_combo_box_changed_cb (GtkComboBox *combo_box, gpointer data)
{
  CallbackData *callback_data = data;
  ((FrogrComboChangedFunc) callback_data->func) (GTK_WIDGET (combo_box), callback_data->data);
}

static void
_sync_header_bar_title_cb (GtkWindow *window, GParamSpec *pspec, gpointer data)
{
  gtk_header_bar_set_title (GTK_HEADER_BAR (data), gtk_window_get_title (window));
}

static gboolean
_delete_event_cb (GtkWidget *widget, GdkEvent *event, gpointer data)
{
  CallbackData *callback_data = data;
  return ((FrogrCloseRequestFunc) callback_data->func) (GTK_WINDOW (widget), callback_data->data);
}

static gboolean
_key_press_event_cb (GtkWidget *widget, GdkEventKey *event, gpointer data)
{
  CallbackData *callback_data = data;

  if (event->keyval != callback_data->keyval
      || (event->state & gtk_accelerator_get_default_mod_mask ()))
    return FALSE;

  ((FrogrShortcutFunc) callback_data->func) (widget, callback_data->data);
  return TRUE;
}

#endif


/* Containers */

void
frogr_box_append (GtkBox *box, GtkWidget *child)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  gtk_box_append (box, child);
#else
  gtk_box_pack_start (box, child, FALSE, TRUE, 0);
  gtk_widget_show (child);
#endif
}

void
frogr_box_pack_start (GtkBox *box, GtkWidget *child, gboolean expand, gboolean fill, guint padding)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  /* Translate GTK 3's packing options into properties of the child */
  if (gtk_orientable_get_orientation (GTK_ORIENTABLE (box)) == GTK_ORIENTATION_HORIZONTAL)
    {
      if (expand)
        {
          gtk_widget_set_hexpand (child, TRUE);
          if (!fill)
            gtk_widget_set_halign (child, GTK_ALIGN_CENTER);
        }
      gtk_widget_set_margin_start (child, gtk_widget_get_margin_start (child) + padding);
      gtk_widget_set_margin_end (child, gtk_widget_get_margin_end (child) + padding);
    }
  else
    {
      if (expand)
        {
          gtk_widget_set_vexpand (child, TRUE);
          if (!fill)
            gtk_widget_set_valign (child, GTK_ALIGN_CENTER);
        }
      gtk_widget_set_margin_top (child, gtk_widget_get_margin_top (child) + padding);
      gtk_widget_set_margin_bottom (child, gtk_widget_get_margin_bottom (child) + padding);
    }

  gtk_box_append (box, child);
#else
  gtk_box_pack_start (box, child, expand, fill, padding);
  gtk_widget_show (child);
#endif
}

void
frogr_grid_attach (GtkGrid *grid, GtkWidget *child, gint left, gint top, gint width, gint height)
{
  gtk_grid_attach (grid, child, left, top, width, height);
#if !GTK_CHECK_VERSION (4, 0, 0)
  gtk_widget_show (child);
#endif
}

void
frogr_notebook_append_page (GtkNotebook *notebook, GtkWidget *child, GtkWidget *tab_label)
{
  gtk_notebook_append_page (notebook, child, tab_label);
#if !GTK_CHECK_VERSION (4, 0, 0)
  gtk_widget_show (child);
  gtk_widget_show (tab_label);
#endif
}

void
frogr_header_bar_pack_start (GtkHeaderBar *header_bar, GtkWidget *child)
{
  gtk_header_bar_pack_start (header_bar, child);
#if !GTK_CHECK_VERSION (4, 0, 0)
  gtk_widget_show (child);
#endif
}

void
frogr_header_bar_pack_end (GtkHeaderBar *header_bar, GtkWidget *child)
{
  gtk_header_bar_pack_end (header_bar, child);
#if !GTK_CHECK_VERSION (4, 0, 0)
  gtk_widget_show (child);
#endif
}

void
frogr_header_bar_set_title_widget (GtkHeaderBar *header_bar, GtkWidget *title_widget)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  gtk_header_bar_set_title_widget (header_bar, title_widget);
#else
  gtk_header_bar_set_custom_title (header_bar, title_widget);
  gtk_widget_show (title_widget);
#endif
}

void
frogr_window_set_child (GtkWindow *window, GtkWidget *child)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  gtk_window_set_child (window, child);
#else
  gtk_container_add (GTK_CONTAINER (window), child);
  gtk_widget_show (child);
#endif
}

void
frogr_button_set_child (GtkButton *button, GtkWidget *child)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  gtk_button_set_child (button, child);
#else
  GtkWidget *old_child = gtk_bin_get_child (GTK_BIN (button));

  if (old_child == child)
    return;

  if (old_child)
    gtk_container_remove (GTK_CONTAINER (button), old_child);

  gtk_container_add (GTK_CONTAINER (button), child);
  gtk_widget_show (child);
#endif
}

GtkWidget *
frogr_scrolled_window_new (GtkWidget *child, gboolean has_frame)
{
  GtkWidget *scrolled_window = NULL;

#if GTK_CHECK_VERSION (4, 0, 0)
  scrolled_window = gtk_scrolled_window_new ();
  gtk_scrolled_window_set_has_frame (GTK_SCROLLED_WINDOW (scrolled_window), has_frame);
  gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (scrolled_window), child);
#else
  scrolled_window = gtk_scrolled_window_new (NULL, NULL);
  if (has_frame)
    gtk_scrolled_window_set_shadow_type (GTK_SCROLLED_WINDOW (scrolled_window), GTK_SHADOW_ETCHED_IN);

  if (child)
    {
      gtk_container_add (GTK_CONTAINER (scrolled_window), child);
      gtk_widget_show (child);
    }
#endif

  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled_window),
                                  GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
  return scrolled_window;
}


/* Widgets */

void
frogr_widget_add_css_class (GtkWidget *widget, const gchar *css_class)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  gtk_widget_add_css_class (widget, css_class);
#else
  gtk_style_context_add_class (gtk_widget_get_style_context (widget), css_class);
#endif
}

void
frogr_widget_class_set_dialog_role (GtkWidgetClass *widget_class)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  gtk_widget_class_set_accessible_role (widget_class, GTK_ACCESSIBLE_ROLE_DIALOG);
#else
  gtk_widget_class_set_accessible_role (widget_class, ATK_ROLE_DIALOG);
#endif
}

GtkWidget *
frogr_image_new_from_icon_name (const gchar *icon_name)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  return gtk_image_new_from_icon_name (icon_name);
#else
  return gtk_image_new_from_icon_name (icon_name, GTK_ICON_SIZE_BUTTON);
#endif
}

GtkWidget *
frogr_button_new_from_icon_name (const gchar *icon_name)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  return gtk_button_new_from_icon_name (icon_name);
#else
  return gtk_button_new_from_icon_name (icon_name, GTK_ICON_SIZE_BUTTON);
#endif
}

GtkWidget *
frogr_button_new_with_icon_and_label (const gchar *icon_name, const gchar *label)
{
  GtkWidget *button = NULL;

#if GTK_CHECK_VERSION (4, 0, 0)
  GtkWidget *box = NULL;

  box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_append (GTK_BOX (box), gtk_image_new_from_icon_name (icon_name));
  gtk_box_append (GTK_BOX (box), gtk_label_new (label));

  button = gtk_button_new ();
  gtk_button_set_child (GTK_BUTTON (button), box);
#else
  button = gtk_button_new_with_label (label);
  gtk_button_set_image (GTK_BUTTON (button), gtk_image_new_from_icon_name (icon_name, GTK_ICON_SIZE_BUTTON));
  gtk_button_set_always_show_image (GTK_BUTTON (button), TRUE);
#endif

  return button;
}

void
frogr_button_set_flat (GtkButton *button)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  gtk_button_set_has_frame (button, FALSE);
#else
  gtk_button_set_relief (button, GTK_RELIEF_NONE);
#endif
}

void
frogr_menu_button_set_icon_name (GtkMenuButton *menu_button, const gchar *icon_name)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  gtk_menu_button_set_icon_name (menu_button, icon_name);
#else
  gtk_button_set_image (GTK_BUTTON (menu_button),
                        gtk_image_new_from_icon_name (icon_name, GTK_ICON_SIZE_BUTTON));
#endif
}

void
frogr_image_set_from_pixbuf (GtkImage *image, GdkPixbuf *pixbuf)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  g_autoptr(GdkTexture) texture = NULL;
  g_autoptr(GBytes) bytes = NULL;
  gint width = 0;
  gint height = 0;

  if (!pixbuf)
    {
      gtk_image_clear (image);
      return;
    }

  width = gdk_pixbuf_get_width (pixbuf);
  height = gdk_pixbuf_get_height (pixbuf);
  bytes = gdk_pixbuf_read_pixel_bytes (pixbuf);
  texture = gdk_memory_texture_new (width, height,
                                    gdk_pixbuf_get_has_alpha (pixbuf)
                                    ? GDK_MEMORY_R8G8B8A8 : GDK_MEMORY_R8G8B8,
                                    bytes, gdk_pixbuf_get_rowstride (pixbuf));

  /* Images are rendered at icon sizes by default in GTK 4 */
  gtk_image_set_from_paintable (image, GDK_PAINTABLE (texture));
  gtk_image_set_pixel_size (image, MAX (width, height));
#else
  gtk_image_set_from_pixbuf (image, pixbuf);
#endif
}

void
frogr_label_set_wrap (GtkLabel *label, gboolean wrap)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  gtk_label_set_wrap (label, wrap);
#else
  gtk_label_set_line_wrap (label, wrap);
#endif
}


/* Check and radio buttons */

GtkWidget *
frogr_radio_button_new_with_mnemonic (GtkWidget *group_member, const gchar *mnemonic)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  GtkWidget *button = NULL;
  RadioGroup *group = NULL;

  button = gtk_check_button_new_with_mnemonic (mnemonic);
  if (group_member)
    {
      gtk_check_button_set_group (GTK_CHECK_BUTTON (button), GTK_CHECK_BUTTON (group_member));
      group = g_object_get_data (G_OBJECT (group_member), RADIO_GROUP_KEY);
    }
  else
    group = g_new0 (RadioGroup, 1);

  group->members = g_slist_prepend (group->members, button);
  g_object_set_data (G_OBJECT (button), RADIO_GROUP_KEY, group);
  g_object_weak_ref (G_OBJECT (button), _radio_group_member_finalized, group);

  return button;
#else
  return gtk_radio_button_new_with_mnemonic_from_widget (group_member ? GTK_RADIO_BUTTON (group_member) : NULL,
                                                         mnemonic);
#endif
}

GSList *
frogr_radio_button_get_group (GtkWidget *radio_button)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  RadioGroup *group = g_object_get_data (G_OBJECT (radio_button), RADIO_GROUP_KEY);
  return group ? group->members : NULL;
#else
  return gtk_radio_button_get_group (GTK_RADIO_BUTTON (radio_button));
#endif
}

gboolean
frogr_check_button_get_active (GtkWidget *button)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  return gtk_check_button_get_active (GTK_CHECK_BUTTON (button));
#else
  return gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (button));
#endif
}

void
frogr_check_button_set_active (GtkWidget *button, gboolean active)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  gtk_check_button_set_active (GTK_CHECK_BUTTON (button), active);
#else
  gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (button), active);
#endif
}

gboolean
frogr_check_button_get_inconsistent (GtkWidget *button)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  return gtk_check_button_get_inconsistent (GTK_CHECK_BUTTON (button));
#else
  return gtk_toggle_button_get_inconsistent (GTK_TOGGLE_BUTTON (button));
#endif
}

void
frogr_check_button_set_inconsistent (GtkWidget *button, gboolean inconsistent)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  gtk_check_button_set_inconsistent (GTK_CHECK_BUTTON (button), inconsistent);
#else
  gtk_toggle_button_set_inconsistent (GTK_TOGGLE_BUTTON (button), inconsistent);
#endif
}


/* Combo boxes */

GtkWidget *
frogr_combo_new_with_strings (const gchar * const *strings)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  return gtk_drop_down_new_from_strings (strings);
#else
  GtkWidget *combo = gtk_combo_box_text_new ();
  gint i;

  for (i = 0; strings[i]; i++)
    gtk_combo_box_text_append_text (GTK_COMBO_BOX_TEXT (combo), strings[i]);

  return combo;
#endif
}

gint
frogr_combo_get_active (GtkWidget *combo)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  guint selected = gtk_drop_down_get_selected (GTK_DROP_DOWN (combo));
  return selected == GTK_INVALID_LIST_POSITION ? -1 : (gint) selected;
#else
  return gtk_combo_box_get_active (GTK_COMBO_BOX (combo));
#endif
}

void
frogr_combo_set_active (GtkWidget *combo, gint index)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  GListModel *model = gtk_drop_down_get_model (GTK_DROP_DOWN (combo));

  /* Nothing selected for out of range values, as with GtkComboBox */
  if (index < 0 || (guint) index >= g_list_model_get_n_items (model))
    gtk_drop_down_set_selected (GTK_DROP_DOWN (combo), GTK_INVALID_LIST_POSITION);
  else
    gtk_drop_down_set_selected (GTK_DROP_DOWN (combo), index);
#else
  gtk_combo_box_set_active (GTK_COMBO_BOX (combo), index);
#endif
}

void
frogr_combo_connect_changed (GtkWidget *combo, FrogrComboChangedFunc func, gpointer data)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  g_signal_connect_data (combo, "notify::selected",
                         G_CALLBACK (_drop_down_selected_cb),
                         _callback_data_new (G_CALLBACK (func), data),
                         _callback_data_free, 0);
#else
  g_signal_connect_data (combo, "changed",
                         G_CALLBACK (_combo_box_changed_cb),
                         _callback_data_new (G_CALLBACK (func), data),
                         _callback_data_free, 0);
#endif
}


/* Entries */

const gchar *
frogr_entry_get_text (GtkWidget *entry)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  return gtk_editable_get_text (GTK_EDITABLE (entry));
#else
  return gtk_entry_get_text (GTK_ENTRY (entry));
#endif
}

void
frogr_entry_set_text (GtkWidget *entry, const gchar *text)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  gtk_editable_set_text (GTK_EDITABLE (entry), text);
#else
  gtk_entry_set_text (GTK_ENTRY (entry), text);
#endif
}

void
frogr_entry_set_width_chars (GtkWidget *entry, gint n_chars)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  gtk_editable_set_width_chars (GTK_EDITABLE (entry), n_chars);
#else
  gtk_entry_set_width_chars (GTK_ENTRY (entry), n_chars);
#endif
}

void
frogr_entry_connect_insert_text (GtkWidget *entry, GCallback callback, gpointer data)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  /* The text is actually inserted in the GtkText inside the entry */
  g_signal_connect (gtk_editable_get_delegate (GTK_EDITABLE (entry)), "insert-text", callback, data);
#else
  g_signal_connect (entry, "insert-text", callback, data);
#endif
}


/* Icons */

void
frogr_icon_theme_add_search_path (const gchar *path)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  gtk_icon_theme_add_search_path (gtk_icon_theme_get_for_display (gdk_display_get_default ()), path);
#else
  gtk_icon_theme_append_search_path (gtk_icon_theme_get_default (), path);
#endif
}


/* Windows */

void
frogr_window_destroy (GtkWindow *window)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  gtk_window_destroy (window);
#else
  gtk_widget_destroy (GTK_WIDGET (window));
#endif
}

GtkWidget *
frogr_header_bar_new_for_window (GtkWindow *window, gboolean show_window_buttons)
{
  GtkWidget *header_bar = gtk_header_bar_new ();

#if GTK_CHECK_VERSION (4, 0, 0)
  gtk_header_bar_set_show_title_buttons (GTK_HEADER_BAR (header_bar), show_window_buttons);
  gtk_window_set_titlebar (window, header_bar);
#else
  gtk_header_bar_set_show_close_button (GTK_HEADER_BAR (header_bar), show_window_buttons);
  gtk_window_set_titlebar (window, header_bar);
  gtk_widget_show (header_bar);

  /* Header bars do not show the title of the window by themselves */
  _sync_header_bar_title_cb (window, NULL, header_bar);
  g_signal_connect_object (window, "notify::title",
                           G_CALLBACK (_sync_header_bar_title_cb),
                           header_bar, 0);
#endif

  return header_bar;
}

void
frogr_window_set_default_widget (GtkWindow *window, GtkWidget *widget)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  gtk_window_set_default_widget (window, widget);
#else
  gtk_widget_set_can_default (widget, TRUE);
  gtk_window_set_default (window, widget);
#endif
}

void
frogr_window_set_dialog_hints (GtkWindow *window)
{
#if !GTK_CHECK_VERSION (4, 0, 0)
  /* GTK 4 lets the compositor decide, based on being modal and transient */
  gtk_window_set_type_hint (window, GDK_WINDOW_TYPE_HINT_DIALOG);
  gtk_window_set_position (window, GTK_WIN_POS_CENTER_ON_PARENT);
#endif
}

void
frogr_window_connect_close_request (GtkWindow *window, FrogrCloseRequestFunc func, gpointer data)
{
#if GTK_CHECK_VERSION (4, 0, 0)
  g_signal_connect (window, "close-request", G_CALLBACK (func), data);
#else
  g_signal_connect_data (window, "delete-event",
                         G_CALLBACK (_delete_event_cb),
                         _callback_data_new (G_CALLBACK (func), data),
                         _callback_data_free, 0);
#endif
}

void
frogr_window_add_shortcut (GtkWindow *window, guint keyval, FrogrShortcutFunc func, gpointer data)
{
  CallbackData *callback_data = _callback_data_new (G_CALLBACK (func), data);

#if GTK_CHECK_VERSION (4, 0, 0)
  GtkEventController *controller = NULL;
  GtkShortcut *shortcut = NULL;

  shortcut = gtk_shortcut_new (gtk_keyval_trigger_new (keyval, 0),
                               gtk_callback_action_new (_shortcut_activated_cb, callback_data, g_free));

  controller = gtk_shortcut_controller_new ();
  gtk_shortcut_controller_add_shortcut (GTK_SHORTCUT_CONTROLLER (controller), shortcut);
  gtk_widget_add_controller (GTK_WIDGET (window), controller);
#else
  callback_data->keyval = keyval;
  g_signal_connect_data (window, "key-press-event",
                         G_CALLBACK (_key_press_event_cb),
                         callback_data,
                         _callback_data_free, 0);
#endif
}

void
frogr_settings_set_prefer_dark_theme (gboolean value)
{
  GtkSettings *settings = gtk_settings_get_default ();

#if GTK_CHECK_VERSION (4, 0, 0)
  /* GTK 4.20 added "gtk-interface-color-scheme", and GTK 4.24 warns
     when "gtk-application-prefer-dark-theme" is used. Look the new
     property up at runtime, since GTK 4.18 is still supported. The
     values are those of GtkInterfaceColorScheme. */
  if (g_object_class_find_property (G_OBJECT_GET_CLASS (settings), "gtk-interface-color-scheme"))
    {
      enum { COLOR_SCHEME_DEFAULT = 1, COLOR_SCHEME_DARK = 2 };

      g_object_set (settings, "gtk-interface-color-scheme",
                    value ? COLOR_SCHEME_DARK : COLOR_SCHEME_DEFAULT, NULL);
      return;
    }
#endif

  g_object_set (settings, "gtk-application-prefer-dark-theme", value, NULL);
}
