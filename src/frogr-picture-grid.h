/*
 * frogr-picture-grid.h -- Grid of thumbnails for the pictures loaded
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
 * The grid of pictures shown in the main view, which takes care of the
 * selection, the context menu, tooltips and dropping files on it. There
 * is a different implementation of this API for each version of GTK.
 *
 * Signals:
 *  - "selection-changed": the set of selected pictures changed.
 *  - "picture-activated": a picture was double-clicked (or activated
 *    with the keyboard), with the activated picture selected.
 *  - "files-dropped": a list of URIs (a GStrv) was dropped on the grid.
 */

#ifndef FROGR_PICTURE_GRID_H
#define FROGR_PICTURE_GRID_H

#include "frogr-gtk-compat.h"
#include "frogr-picture.h"

#include <gtk/gtk.h>

G_BEGIN_DECLS

#define FROGR_TYPE_PICTURE_GRID (frogr_picture_grid_get_type())

G_DECLARE_FINAL_TYPE (FrogrPictureGrid, frogr_picture_grid, FROGR, PICTURE_GRID, FrogrBin)

/* Returns the markup for the tooltip of a picture, or NULL for none */
typedef gchar *(*FrogrPictureGridTooltipFunc) (FrogrPicture *picture, gpointer data);

GtkWidget *frogr_picture_grid_new (void);

void frogr_picture_grid_set_context_menu (FrogrPictureGrid *self, GMenuModel *menu_model);

void frogr_picture_grid_set_tooltip_func (FrogrPictureGrid *self,
                                          FrogrPictureGridTooltipFunc func,
                                          gpointer data);

void frogr_picture_grid_set_locked (FrogrPictureGrid *self, gboolean locked);

void frogr_picture_grid_append (FrogrPictureGrid *self, FrogrPicture *picture);

void frogr_picture_grid_remove (FrogrPictureGrid *self, FrogrPicture *picture);

void frogr_picture_grid_reorder (FrogrPictureGrid *self, GSList *pictures);

GSList *frogr_picture_grid_get_selected (FrogrPictureGrid *self);

gint frogr_picture_grid_get_n_selected (FrogrPictureGrid *self);

void frogr_picture_grid_unselect_all (FrogrPictureGrid *self);

G_END_DECLS  /* FROGR_PICTURE_GRID_H */

#endif
