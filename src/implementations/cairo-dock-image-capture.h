/*
 * cairo-dock-image-capture.h
 * 
 * Use the ext-image-copy-capture and ext-image-copy-capture protocols
 * to grab screenshots of running apps.
 * 
 * Copyright 2026 Daniel Kondor <kondor.dani@gmail.com>
 * 
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 3
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 * 
 */

#ifndef CAIRO_DOCK_IMAGE_CAPTURE_H
#define CAIRO_DOCK_IMAGE_CAPTURE_H

#include "wayland-ext-toplevel-list-client-protocol.h" // for identifying windows
#include <wayland-client.h>
#include <glib.h>
#include "cairo-dock-windows-manager-priv.h"

void cairo_dock_image_capture_get_thumbnail_surface (GldiWindowActor *actor, struct ext_foreign_toplevel_handle_v1 *handle,
	gboolean bPreferOpenGL, GCancellable *pCancel, GldiWindowThumbnailCallback pCB, gpointer user_data);

gboolean cairo_dock_image_capture_try_init (struct wl_registry *registry);

#endif

