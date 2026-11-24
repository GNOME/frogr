/*
 * frogr-check-list.h -- List of items that can be checked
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
 * A list of items (e.g. sets or groups) with a check box, a name and a
 * number of elements, sortable by any of these columns, used to choose
 * where to add pictures to. There is a different implementation of this
 * API for each version of GTK.
 */

#ifndef FROGR_CHECK_LIST_H
#define FROGR_CHECK_LIST_H

#include "frogr-gtk-compat.h"

#include <gtk/gtk.h>

G_BEGIN_DECLS

#define FROGR_TYPE_CHECK_LIST (frogr_check_list_get_type())

G_DECLARE_FINAL_TYPE (FrogrCheckList, frogr_check_list, FROGR, CHECK_LIST, FrogrBin)

GtkWidget *frogr_check_list_new (const gchar *name_title);

void frogr_check_list_append (FrogrCheckList *self,
                              GObject *item,
                              const gchar *name,
                              gint n_elements,
                              gboolean checked);

/* Returns the items checked, in the order they were appended (the items
   are owned by the check list, so just free the list with g_slist_free) */
GSList *frogr_check_list_get_checked (FrogrCheckList *self);

G_END_DECLS  /* FROGR_CHECK_LIST_H */

#endif
