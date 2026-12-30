/*
 * cairo-dock-image-capture.c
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

#define _GNU_SOURCE // needed for memfd_create

#include "cairo-dock-image-capture.h"
#include "cairo-dock-wayland-manager.h"
#include "cairo-dock-log.h"

#include "wayland-ext-image-capture-source-client-protocol.h"
#include "wayland-ext-image-copy-capture-client-protocol.h"
#include <wayland-client-protocol.h> // for wl_shm

#include <sys/mman.h> // memfd_create
#include <stdlib.h> // mkostemp
#include <unistd.h> // unlink
#include <fcntl.h>

#ifdef __linux__
#define HAVE_MEMFD
#endif

#ifdef __FreeBSD__
#include <sys/param.h>
#if __FreeBSD_version >= 1300000
#define HAVE_MEMFD
#endif
#endif

#ifdef __NetBSD__
#include <sys/param.h>
#if __NetBSD_Version__ >= 1100000000
#define HAVE_MEMFD
#endif
#endif



static struct wl_shm *s_wl_shm = NULL;
static struct ext_image_copy_capture_manager_v1 *s_manager = NULL;
static struct ext_foreign_toplevel_image_capture_source_manager_v1 *s_source = NULL;

static void _wl_shm_format (G_GNUC_UNUSED void *data, G_GNUC_UNUSED struct wl_shm *wl_shm, G_GNUC_UNUSED uint32_t format)
{
	/* don't care -- we assume that any format we got from the copy-capture interface will be supported */
}

static struct wl_shm_listener shm_listener = { .format = _wl_shm_format };

static void _buffer_release (G_GNUC_UNUSED void *data, G_GNUC_UNUSED struct wl_buffer *wl_buffer)
{
	/* unused, we get the ready event instead */
}

static struct wl_buffer_listener buffer_listener = { .release = _buffer_release };



typedef struct _CDImgCaptureData {
	GldiWindowActor *actor;
	gboolean bPreferOpenGL;
	GCancellable *pCancel;
	GldiWindowThumbnailCallback pCB;
	gpointer user_data;
	
	struct ext_image_copy_capture_session_v1 *session;
	// pending properties
	uint32_t pending_w, pending_h, pending_shm_format;
	// last received properties (already got a done event)
	uint32_t w, h, shm_format;
	gboolean done; // whether we received the done event since processing the last one (or ever)
	guint uSidRetry; // waiting for new size to retry
	
	// current buffer
	int fd;
	struct wl_buffer *buf;
	uint32_t buf_w, buf_h, buf_shm_format;
	size_t stride;
} CDImgCaptureData;

static gboolean _create_frame (CDImgCaptureData *pData);

static void _free_capture_data (CDImgCaptureData *pData)
{
	gldi_object_unref (GLDI_OBJECT (pData->actor));
	if (pData->pCancel) g_object_unref (pData->pCancel);
	if (pData->buf) wl_buffer_destroy (pData->buf);
	if (pData->fd != -1) close (pData->fd);
	if (pData->session) ext_image_copy_capture_session_v1_destroy (pData->session);
	if (pData->uSidRetry) g_source_remove (pData->uSidRetry);
	g_free (pData);
}

static void _capture_failed (CDImgCaptureData *pData)
{
	pData->pCB (pData->actor, NULL, pData->user_data);
	_free_capture_data (pData);
}

static gboolean _cancel_capture_delayed (gpointer data)
{
	_capture_failed ((CDImgCaptureData*)data);
	return G_SOURCE_REMOVE;
}


typedef struct _CDImgBufferData {
	void *data;
	size_t size;
} CDImgBufferData;

static void _free_buffer_data (void *data)
{
	CDImgBufferData *pData = (CDImgBufferData*)data;
	munmap (pData->data, pData->size);
	g_free (pData);
}

static gboolean _format_has_alpha (uint32_t format)
{
	switch (format)
	{
		// supported formats with an alpha channel
		case WL_SHM_FORMAT_ARGB8888:
		case WL_SHM_FORMAT_ABGR8888:
		case WL_SHM_FORMAT_RGBA8888:
		case WL_SHM_FORMAT_BGRA8888:
			return TRUE;
		default:
			return FALSE;
	}
}

static void _convert_img (void *buf, const CDImgCaptureData *pData)
{
	const size_t w = pData->buf_w;
	const size_t h = pData->buf_h;
	const size_t s = pData->stride;
	size_t i, j;
	unsigned char *x = (unsigned char*)buf;
	switch (pData->buf_shm_format)
	{
		case WL_SHM_FORMAT_ARGB8888:
		case WL_SHM_FORMAT_XRGB8888:
			//!! TODO: endianness conversion??
			// Cairo expects "native-endian", while all formats are 
			// described as little endian. So no conversian is needed
			// on x86 and most other modern architectures though.
			break; // nothing to do
		case WL_SHM_FORMAT_ABGR8888:
		case WL_SHM_FORMAT_XBGR8888:
			for (i = 0; i < h; i++)
			{
				const size_t b = i * s;
				for (j = 0; j < w; j++)
				{
					const size_t b2 = b + 4 * j; // all formats are 32-bits
					// swap the 2nd and 4th byte (in little endian)
					unsigned char y = x[b2];
					x[b2] = x[b2 + 2];
					x[b2 + 2] = y;
				}
			}
			break;
		case WL_SHM_FORMAT_RGBA8888:
		case WL_SHM_FORMAT_RGBX8888:
			for (i = 0; i < h; i++)
			{
				size_t b = i * s;
				for (j = 0; j < w; j++)
				{
					size_t b2 = b + 4 * j; // all formats are 32-bits
					// shift all
					unsigned char a = x[b2];
					x[b2] = x[b2 + 1];
					x[b2 + 1] = x[b2 + 2];
					x[b2 + 2] = x[b2 + 3];
					x[b2 + 3] = a;
				}
			}
			break;
		case WL_SHM_FORMAT_BGRA8888:
		case WL_SHM_FORMAT_BGRX8888:
			for (i = 0; i < h; i++)
			{
				size_t b = i * s;
				for (j = 0; j < w; j++)
				{
					size_t b2 = b + 4 * j; // all formats are 32-bits
					// swap all
					unsigned char tmp[4] = {x[b2], x[b2 + 1], x[b2 + 2], x[b2 + 3]};
					x[b2] = tmp[3];
					x[b2 + 1] = tmp[2];
					x[b2 + 2] = tmp[1];
					x[b2 + 3] = tmp[0];
				}
			}
			break;
	}
	
	// we need to premultiply alpha as well
	if (_format_has_alpha (pData->buf_shm_format))
		for (i = 0; i < h; i++)
		{
			size_t b = i * s;
			for (j = 0; j < w; j++)
			{
				size_t k, b2 = b + 4 * j;
				unsigned int a = x[b2 + 3];
				for (k = 0; k < 3; k++)
					x[b2 + k] = (unsigned char)( (x[b2 + k] * a) / 255U );
			}
		}
}


/* ext_image_copy_capture_frame listeners */
static void _transform (G_GNUC_UNUSED void *data,
	G_GNUC_UNUSED struct ext_image_copy_capture_frame_v1 *frame, G_GNUC_UNUSED uint32_t transform)
{
	/** TODO ?? **/
}

static void _damage (G_GNUC_UNUSED void *data,
	G_GNUC_UNUSED struct ext_image_copy_capture_frame_v1 *frame,
	G_GNUC_UNUSED int32_t x, G_GNUC_UNUSED int32_t y,
	G_GNUC_UNUSED int32_t width, G_GNUC_UNUSED int32_t height)
{
	/* don't care, we always only capture one frame */
}

static void _presentation_time (G_GNUC_UNUSED void *data,
	G_GNUC_UNUSED struct ext_image_copy_capture_frame_v1 *frame,
	G_GNUC_UNUSED uint32_t tv_sec_hi, G_GNUC_UNUSED uint32_t tv_sec_lo,
	G_GNUC_UNUSED uint32_t tv_nsec)
{
	/* don't care, we just want to frab one frame */
}

static void _frame_ready (void *data, struct ext_image_copy_capture_frame_v1 *frame)
{
	ext_image_copy_capture_frame_v1_destroy (frame);
	static const cairo_user_data_key_t s_key = {0};
	
	CDImgCaptureData *pData = (CDImgCaptureData*)data;
	if (pData->pCancel && g_cancellable_is_cancelled (pData->pCancel))
	{
		_capture_failed (pData);
		return;
	}
	
	// read the results from our buffer and create a Cairo surface from it
	size_t buf_size = pData->stride * pData->buf_h;
	void *buf = mmap (NULL, buf_size, PROT_READ | PROT_WRITE, MAP_SHARED, pData->fd, 0);
	if (buf)
	{
		_convert_img (buf, pData);
		
		CairoDockImageBuffer img = {0};
		img.pSurface = cairo_image_surface_create_for_data ((unsigned char*)buf,
			_format_has_alpha (pData->buf_shm_format) ? CAIRO_FORMAT_ARGB32 : CAIRO_FORMAT_RGB24,
			pData->buf_w, pData->buf_h, (int)pData->stride);
		img.iWidth = pData->buf_w;
		img.iHeight = pData->buf_h;
		CDImgBufferData *pBufData = g_new (CDImgBufferData, 1);
		pBufData->data = buf;
		pBufData->size = buf_size;
		cairo_surface_set_user_data (img.pSurface, &s_key, pBufData, _free_buffer_data);
		
		pData->pCB (pData->actor, &img, pData->user_data);
		
		cairo_dock_unload_image_buffer (&img);
		_free_capture_data (pData);
	}
	else _capture_failed (pData);
}

static void _frame_failed (void *data, struct ext_image_copy_capture_frame_v1 *frame, G_GNUC_UNUSED uint32_t reason)
{
	ext_image_copy_capture_frame_v1_destroy (frame);
	
	cd_debug ("%u", reason);
	
	CDImgCaptureData *pData = (CDImgCaptureData*)data;
	
	gboolean bRetry = TRUE;
	if (pData->pCancel && g_cancellable_is_cancelled (pData->pCancel)) bRetry = FALSE;
	else if (reason != EXT_IMAGE_COPY_CAPTURE_FRAME_V1_FAILURE_REASON_BUFFER_CONSTRAINTS) bRetry = FALSE;
	else if (pData->done)
	{
		// we got a new set of properties, we may be able to retry with them
		if (pData->w == pData->buf_w && pData->h == pData->buf_h) bRetry = FALSE; // if the same size, things will likely not work
		if (pData->shm_format == (uint32_t)-1) bRetry = FALSE; // unsupported format
	}
	
	if (bRetry)
	{
		wl_buffer_destroy (pData->buf);
		pData->buf = NULL;
		close (pData->fd);
		pData->fd = -1;
		if (pData->done) bRetry = _create_frame (pData); // retry immediately
		else
		{
			// we have not received a new size yet, we can wait a bit more (but not indefinitely)
			pData->uSidRetry = g_timeout_add (100, _cancel_capture_delayed, pData);
			return;
		}
	}
	if (!bRetry) _capture_failed (pData);
}

struct ext_image_copy_capture_frame_v1_listener frame_listener = {
	.transform = _transform,
	.damage = _damage,
	.presentation_time = _presentation_time,
	.ready = _frame_ready,
	.failed = _frame_failed
};


/* ext_image_copy_capture_session listeners */
static void _buffer_size (void *data,
	G_GNUC_UNUSED struct ext_image_copy_capture_session_v1 *session,
	uint32_t width, uint32_t height)
{
	CDImgCaptureData *pData = (CDImgCaptureData*)data;
	pData->pending_w = width;
	pData->pending_h = height;
}

static void _shm_format (void *data,
	G_GNUC_UNUSED struct ext_image_copy_capture_session_v1 *session,
	uint32_t format)
{
	CDImgCaptureData *pData = (CDImgCaptureData*)data;
	
	cd_debug ("%u", format);
	
	switch (format)
	{
		case WL_SHM_FORMAT_ARGB8888:
			pData->pending_shm_format = format; // our preferred format
			break;
		case WL_SHM_FORMAT_XRGB8888:
			// prefer this compared to any other that does not have an alpha channel
			if (!_format_has_alpha (pData->pending_shm_format))
				pData->pending_shm_format = format;
			break;
		case WL_SHM_FORMAT_ABGR8888:
		case WL_SHM_FORMAT_RGBA8888:
		case WL_SHM_FORMAT_BGRA8888:
			// prefer this as long as we have not already seen ARGB
			if (pData->pending_shm_format != WL_SHM_FORMAT_ARGB8888)
				pData->pending_shm_format = format;
			break;
		case WL_SHM_FORMAT_XBGR8888:
		case WL_SHM_FORMAT_RGBX8888:
		case WL_SHM_FORMAT_BGRX8888:
			if (!_format_has_alpha (pData->pending_shm_format) &&
				pData->pending_shm_format != WL_SHM_FORMAT_XRGB8888)
					pData->pending_shm_format = format;
			break;
		default:
			break;
	}
}

static void _dmabuf_device (G_GNUC_UNUSED void *data,
	G_GNUC_UNUSED struct ext_image_copy_capture_session_v1 *session,
	G_GNUC_UNUSED struct wl_array *device)
{
	/* we don't support GPU buffers yet */
}

static void _dmabuf_format (G_GNUC_UNUSED void *data,
	G_GNUC_UNUSED struct ext_image_copy_capture_session_v1 *session,
	G_GNUC_UNUSED uint32_t format, G_GNUC_UNUSED struct wl_array *modifiers)
{
	/* we don't support GPU buffers yet */
}

static void _done (void *data, G_GNUC_UNUSED struct ext_image_copy_capture_session_v1 *session)
{
	CDImgCaptureData *pData = (CDImgCaptureData*)data;
	pData->done = TRUE;
	pData->w = pData->pending_w;
	pData->h = pData->pending_h;
	pData->shm_format = pData->pending_shm_format;
	pData->pending_shm_format = (uint32_t)-1; // reset
	
	if (pData->uSidRetry)
	{
		// we were waiting to retry, remove the callback to cancel
		g_source_remove (pData->uSidRetry);
		pData->uSidRetry = 0;
	}
	
	cd_debug ("w: %u, h: %u, format: %u", pData->w, pData->h, pData->shm_format);
	
	// if we are in the process of capturing a frame, we have to wait for a ready or failed event
	if (pData->buf) return;
	
	gboolean bStarted = FALSE;
	if (!(pData->pCancel && g_cancellable_is_cancelled (pData->pCancel)) // if the request has not been cancelled
		&& pData->w && pData->h && pData->shm_format != (uint32_t)-1 // and we have a valid size and format
		&& pData->w != pData->buf_w && pData->h != pData->buf_h) // and we have not tried with this size yet
	{
		bStarted = _create_frame (pData); // try to start to grab a frame
	}
	
	if (!bStarted) _capture_failed (pData); // will free pData
}

void _stopped (void *data, G_GNUC_UNUSED struct ext_image_copy_capture_session_v1 *session)
{
	CDImgCaptureData *pData = (CDImgCaptureData*)data;
	if (pData->buf) return; // a capture attempt is running, we need to wait for its failed event
	
	// if we got here, the session stopped before we could try to grab a frame, we just signal an error
	_capture_failed (pData); // will free data, including the session object
}

struct ext_image_copy_capture_session_v1_listener session_listener = {
	.buffer_size = _buffer_size,
	.shm_format = _shm_format,
	.dmabuf_device = _dmabuf_device,
	.dmabuf_format = _dmabuf_format,
	.done = _done,
	.stopped = _stopped
};


static gboolean _create_frame (CDImgCaptureData *pData)
{
	// we have a valid image, create a frame
	pData->done = FALSE;
	pData->buf_h = pData->h;
	pData->buf_w = pData->w;
	pData->buf_shm_format = pData->shm_format;
	uint32_t format = pData->shm_format;
	
	// create a buffer
	size_t buf_size = pData->buf_h;
	size_t stride = cairo_format_stride_for_width (
		_format_has_alpha (format) ? CAIRO_FORMAT_ARGB32 : 
		CAIRO_FORMAT_RGB24, pData->buf_w);
	buf_size *= stride;
	if (buf_size > INT_MAX)
	{
		cd_warning ("Buffer size too large!");
		return FALSE;
	}
	
	int fd = -1;
#ifdef HAVE_MEMFD
	// memfd_create () is supported on Linux 3.17 and newer; also FreeBSD 13
	// and NetBSD 11
	fd = memfd_create ("Cairo-Dock-XGamma", MFD_CLOEXEC | MFD_ALLOW_SEALING);
#else
	// mkostemp () is supported on at least FreeBSD 10.0 (released in 2014),
	// NetBSD 7.0 (2015), OpenBSD 5.7 (2015) and DragonflyBSD 4.8 (2017)
	char *tmpname = g_strdup_printf ("%s/cd-img-XXXXXX", g_get_tmp_dir ());
	fd = mkostemp (tmpname, O_CLOEXEC);
	if (fd >= 0) unlink (tmpname); // delete the file, only keep the fd
	g_free (tmpname);
#endif
	if (fd == -1)
	{
		cd_warning ("Cannot create memfd for thumbnail image buffer");
		return FALSE;
	}
	
	if (ftruncate (fd, buf_size))
	{
		close (fd);
		cd_warning ("Cannot set file size");
		return FALSE;
	}
	
#ifdef HAVE_MEMFD
	// seals available since Linux 3.17
	if (fcntl (fd, F_ADD_SEALS, F_SEAL_GROW | F_SEAL_SHRINK) == -1)
		cd_warning ("Cannot seal fd");
#endif
	
	struct wl_shm_pool *pool = wl_shm_create_pool (s_wl_shm, fd, (int)buf_size);
	struct wl_buffer *buf = wl_shm_pool_create_buffer (pool, 0, pData->w, pData->h, stride, format);
	wl_shm_pool_destroy (pool);
	wl_buffer_add_listener (buf, &buffer_listener, NULL);
	
	// attach buffer and capture
	struct ext_image_copy_capture_frame_v1 *frame =
		ext_image_copy_capture_session_v1_create_frame (pData->session);
	ext_image_copy_capture_frame_v1_attach_buffer (frame, buf);
	ext_image_copy_capture_frame_v1_damage_buffer (frame, 0, 0, pData->w, pData->h);
	ext_image_copy_capture_frame_v1_capture (frame);
	ext_image_copy_capture_frame_v1_add_listener (frame, &frame_listener, pData);
	
	pData->buf = buf;
	pData->fd = fd;
	pData->stride = stride;
	
	return TRUE;
}

void cairo_dock_image_capture_get_thumbnail_surface (GldiWindowActor *actor, struct ext_foreign_toplevel_handle_v1 *handle,
	gboolean bPreferOpenGL, GCancellable *pCancel, GldiWindowThumbnailCallback pCB, gpointer user_data)
{
	struct ext_image_capture_source_v1 *src = 
		ext_foreign_toplevel_image_capture_source_manager_v1_create_source (s_source, handle);
	struct ext_image_copy_capture_session_v1 *session = src ?
		ext_image_copy_capture_manager_v1_create_session (s_manager, src, 0) : NULL;
	
	if (session)
	{
		CDImgCaptureData *pData = g_new0 (CDImgCaptureData, 1);
		pData->pending_shm_format = (uint32_t)-1;
		pData->fd = -1;
		
		gldi_object_ref (GLDI_OBJECT (actor));
		pData->actor = actor;
		pData->pCancel = pCancel ? g_object_ref (pCancel) : NULL;
		pData->pCB = pCB;
		pData->user_data = user_data;
		pData->bPreferOpenGL = bPreferOpenGL; // not used
		pData->session = session;
		
		ext_image_copy_capture_session_v1_add_listener (session, &session_listener, pData);
	}
	else pCB (actor, NULL, user_data);
	
	if (src) ext_image_capture_source_v1_destroy (src);
}

gboolean cairo_dock_image_capture_try_init (struct wl_registry *registry)
{
	uint32_t shm_id, shm_version, capture_id, capture_version, source_id, source_version;
	
	const GldiWaylandProtocolInfo *info = gldi_wayland_get_global (wl_shm_interface.name);
	if (!info) return FALSE;
	shm_id = info->id;
	shm_version = info->version;
	
	info = gldi_wayland_get_global (ext_image_copy_capture_manager_v1_interface.name);
	if (!info) return FALSE;
	capture_id = info->id;
	capture_version = info->version;
	
	info = gldi_wayland_get_global (ext_foreign_toplevel_image_capture_source_manager_v1_interface.name);
	if (!info) return FALSE;
	source_id = info->id;
	source_version = info->version;
	
	if (shm_version > (uint32_t)wl_shm_interface.version)
		shm_version = wl_shm_interface.version;
	if (capture_version > (uint32_t)ext_image_copy_capture_manager_v1_interface.version)
		capture_version = ext_image_copy_capture_manager_v1_interface.version;
	if (source_version  > (uint32_t)ext_foreign_toplevel_image_capture_source_manager_v1_interface.version)
		source_version  = ext_foreign_toplevel_image_capture_source_manager_v1_interface.version;
	
	s_wl_shm  = wl_registry_bind (registry, shm_id, &wl_shm_interface, shm_version);
	s_manager = wl_registry_bind (registry, capture_id, &ext_image_copy_capture_manager_v1_interface, capture_version);
	s_source  = wl_registry_bind (registry, source_id, &ext_foreign_toplevel_image_capture_source_manager_v1_interface, source_version);
	
	if (s_wl_shm) wl_shm_add_listener (s_wl_shm, &shm_listener, NULL);
	
	if (!(s_manager && s_source && s_wl_shm))
	{
		cd_warning ("Cannot bind image capture protocols!");
		if (s_wl_shm)
		{
			wl_shm_destroy (s_wl_shm);
			s_wl_shm = NULL;
		}
		if (s_manager)
		{
			ext_image_copy_capture_manager_v1_destroy (s_manager);
			s_manager = NULL;
		}
		if (s_source)
		{
			ext_foreign_toplevel_image_capture_source_manager_v1_destroy (s_source);
			s_source = NULL;
		}
		return FALSE;
	}
	
	// note: no events on the main objects
	return TRUE;
}


