
SET(impl_SRCS
	gdk-move-to-rect-hack.c            	 gdk-move-to-rect-hack.h
	cairo-dock-gauge.c                   cairo-dock-gauge.h
	cairo-dock-graph.c                   cairo-dock-graph.h
	cairo-dock-progressbar.c             cairo-dock-progressbar.h
	cairo-dock-hiding-effect.c           cairo-dock-hiding-effect.h
	cairo-dock-icon-container.c          cairo-dock-icon-container.h
	cairo-dock-default-view.c            cairo-dock-default-view.h
	cairo-dock-gio-vfs.c                 cairo-dock-gio-vfs.h
	cairo-dock-compiz-integration.c      cairo-dock-compiz-integration.h
	cairo-dock-kwin-integration.c        cairo-dock-kwin-integration.h
	cairo-dock-cinnamon-integration.c    cairo-dock-cinnamon-integration.h
	cairo-dock-wayfire-integration.c     cairo-dock-wayfire-integration.h
	cairo-dock-niri-integration.c        cairo-dock-niri-integration.h
	cairo-dock-systemd-integration.c     cairo-dock-systemd-integration.h
	cairo-dock-X-manager.c               cairo-dock-X-manager.h
	cairo-dock-X-utilities.c             cairo-dock-X-utilities.h
	cairo-dock-glx.c                     cairo-dock-glx.h
	cairo-dock-egl.c                     cairo-dock-egl.h
	cairo-dock-wayland-manager.c         cairo-dock-wayland-manager.h         cairo-dock-wayland-manager-priv.h
	cairo-dock-logout-backend.c          cairo-dock-logout-backend.h
)
#if ("${HAVE_X11}")
#	SET(impl_SRCS ${impl_SRCS}
#		cairo-dock-X-manager.c               cairo-dock-X-manager.h
#		cairo-dock-glx.c                     cairo-dock-glx.h
#	)
#endif()

if(HAVE_WAYLAND)
	SET(impl_SRCS
		${impl_SRCS}
		cairo-dock-wayland-hotspots.c        cairo-dock-wayland-hotspots.h
	)
endif()

if(WaylandScanner_FOUND)
	SET(impl_SRCS
		${impl_SRCS}
		cairo-dock-wayland-wm.c              cairo-dock-wayland-wm.h
		cairo-dock-foreign-toplevel.c        cairo-dock-foreign-toplevel.h
		cairo-dock-cosmic-toplevel.c         cairo-dock-cosmic-toplevel.h
		cairo-dock-plasma-window-manager.c   cairo-dock-plasma-window-manager.h
		cairo-dock-plasma-virtual-desktop.c  cairo-dock-plasma-virtual-desktop.h
		cairo-dock-ext-workspaces.c          cairo-dock-ext-workspaces.h
		cairo-dock-image-capture.c           cairo-dock-image-capture.h
	)

	ecm_add_wayland_client_protocol(
		impl_SRCS
		PROTOCOL "proto/wayfire-shell-unstable-v2.xml"
		BASENAME "wayfire-shell")
	ecm_add_wayland_client_protocol(
		impl_SRCS
		PROTOCOL "proto/ext-image-capture-source-v1.xml"
		BASENAME "ext-image-capture-source")
	ecm_add_wayland_client_protocol(
		impl_SRCS
		PROTOCOL "proto/ext-image-copy-capture-v1.xml"
		BASENAME "ext-image-copy-capture")
	ecm_add_wayland_client_protocol(
		impl_SRCS
		PROTOCOL "proto/plasma-window-management.xml"
		BASENAME "plasma-window-management")
	ecm_add_wayland_client_protocol(
		impl_SRCS
		PROTOCOL "proto/wlr-foreign-toplevel-management-unstable-v1.xml"
		BASENAME "wlr-foreign-toplevel-management")
	ecm_add_wayland_client_protocol(
		impl_SRCS
		PROTOCOL "proto/cosmic-toplevel-info-unstable-v1.xml"
		BASENAME "cosmic-toplevel-info")
	ecm_add_wayland_client_protocol(
		impl_SRCS
		PROTOCOL "proto/cosmic-toplevel-management-unstable-v1.xml"
		BASENAME "cosmic-toplevel-management")
	ecm_add_wayland_client_protocol(
		impl_SRCS
		PROTOCOL "proto/cosmic-overlap-notify-unstable-v1.xml"
		BASENAME "cosmic-overlap-notify")
	ecm_add_wayland_client_protocol(
		impl_SRCS
		PROTOCOL "proto/cosmic-workspace-unstable-v1.xml"
		BASENAME "cosmic-workspace")
	ecm_add_wayland_client_protocol(
		impl_SRCS
		PROTOCOL "proto/ext-workspace-v1.xml"
		BASENAME "ext-workspace")
	ecm_add_wayland_client_protocol(
		impl_SRCS
		PROTOCOL "proto/ext-foreign-toplevel-list-v1.xml"
		BASENAME "ext-toplevel-list")
	ecm_add_wayland_client_protocol(
		impl_SRCS
		PROTOCOL "proto/plasma-virtual-desktop.xml"
		BASENAME "plasma-virtual-desktop")
	ecm_add_wayland_client_protocol(
		impl_SRCS
		PROTOCOL "proto/wlr-layer-shell-unstable-v1.xml"
		BASENAME "layer-shell")
	ecm_add_wayland_client_protocol(
		impl_SRCS
		PROTOCOL "proto/xdg-shell.xml"
		BASENAME "xdg-shell")
	ecm_add_wayland_client_protocol(
		impl_SRCS
		PROTOCOL "proto/xdg-output-unstable-v1.xml"
		BASENAME "xdg-output")
endif()

add_library(implementations STATIC ${impl_SRCS})
add_definitions (-fPIC)
add_definitions (-DSHARE_DATA_DIR="${pkgdatadir}")

link_directories(
	${PACKAGE_LIBRARY_DIRS}
	${WAYLAND_LIBRARY_DIRS}
	${WAYLAND_EGL_LIBRARY_DIRS}
	${GTKLAYERSHELL_LIBRARY_DIRS}
	${EGL_LIBRARY_DIRS}
	${GTK_LIBRARY_DIRS}
	${JSON_LIBRARY_DIRS}
	${EVDEV_LIBRARY_DIRS})

include_directories(
	${PACKAGE_INCLUDE_DIRS}
	${WAYLAND_INCLUDE_DIRS}
	${WAYLAND_EGL_INCLUDE_DIRS}
	${GTKLAYERSHELL_INCLUDE_DIRS}
	${EGL_INCLUDE_DIRS}
	${GTK_INCLUDE_DIRS}
	${JSON_INCLUDE_DIRS}
	${EVDEV_INCLUDE_DIRS}
	${CMAKE_SOURCE_DIR}/src/gldit
	${CMAKE_BINARY_DIR}/src/gldit
	${CMAKE_SOURCE_DIR}/src/implementations
	${CMAKE_CURRENT_BINARY_DIR})

########### install files ###############

install (FILES
	cairo-dock-gauge.h
	cairo-dock-graph.h
	cairo-dock-progressbar.h
	cairo-dock-wayland-manager.h
	DESTINATION ${includedir}/cairo-dock/implementations)  # thoses are needed to expose the attributes of the data-renderers to the plug-ins.
