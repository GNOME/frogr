/*
 * frogr-gtk-compat.h -- Helpers to build frogr with different GTK versions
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
 * This is the only place, together with the GTK specific implementations
 * of some widgets under src/gtk3 and src/gtk4, where code depending on
 * the GTK version being used is allowed. Everything else should be
 * written in terms of the API common to all the supported versions, and
 * the helpers defined here for those cases where the API is different
 * but equivalent.
 */

#ifndef FROGR_GTK_COMPAT_H
#define FROGR_GTK_COMPAT_H

#include <gtk/gtk.h>

G_BEGIN_DECLS

/* Base type for composite widgets wrapping a single child (macros, and
   not typedefs, so that G_DECLARE_*_TYPE can find the autoptr functions) */
#define FrogrBin GtkBin
#define FrogrBinClass GtkBinClass
#define FROGR_TYPE_BIN GTK_TYPE_BIN

G_END_DECLS

#endif /* FROGR_GTK_COMPAT_H */
