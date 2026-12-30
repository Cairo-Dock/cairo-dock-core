# Release notes

The purpose of this document is to collect future release notes during development. The last entry will typically be the current, unreleased development version.


## 3.8.0 (unreleased)

Main changes:

 - Support tracking window positions on Wayfire (in the Switcher applet).
 - Thumbnails for minimized windows on Wayland (requires the ext-image-copy-capture and
   ext-foreign-toplevel-list protocols; currently works on Wayfire and Cosmic).

Breaking changes, known issues:

 - On Wayfire, tracking window overlaps now requires setting `workarounds.app_id_mode = full` in
   Wayfire's config (in `wayfire.ini` or in WCM). See [here](https://github.com/WayfireWM/wayfire/wiki/Configuration#workaroundsapp_id_mode)
   or [here](https://github.com/Cairo-Dock/cairo-dock-core/wiki/Tips-&-tricks#additional-window-states) for more information.
 - On Wayfire, tracking workspaces only works with a single output. If you have multiple outputs, the switcher applet will likely be wrong.

## 3.7.0

Main changes:

 - Support tracking window overlaps with the dock on Wayfire and Cosmic.
 - Support setting keybindings on Wayfire.
 - Improve setting the minimize positions of apps, especially when in subdocks.
 - Option to scale docks' size differently on Wayland and X11.
 - Some adjustments for better integration to your desktop, including MATE,
   Cinnamon and Xfce.
 - Xgamma plugin: basic Wayland support (requires wlr_gamma_control).
 - Many bugfixes and small improvements!

Breaking changes, known issues:

 - Proxy settings have been removed; Cairo-Dock now always uses the system proxy.
 - Storage of saved passwords (for the Mail plugin) now uses the system keyring
   instead of plaintext storage in Cairo-Dock's config. You will need to reenter
   any saved passwords. Note that passwords are still readable by unsandboxed apps.
 - The X11 session shipped with Cairo-Dock rely on gnome-session and only work with
   versions up to 49. If you have GNOME 50 or later on your system, these sessions
   will no longer be available. It is recommended to look into one of the supported
   Wayland desktop environments or compositors, e.g. KDE Plasma, Wayfire or Cosmic.
   If you prefer to use X11, we recommend using one of the actively developed X11
   DEs, such as Xfce, MATE or Cinnamon, and setting Cairo-Dock to start automatically
   on login. See our wiki for further useful information: https://github.com/Cairo-Dock/cairo-dock-core/wiki
 - The Mail plugin will not work if your system has libetpan 2.0.0 or newer.
   We are currently working on a fix and will release an update soon.
 - The separate desktop environment integration plugins (GNOME, KDE, Xfce) have
   been merged together to a single plugin that is now called "Desktop integration".
   For most users, the change will work well. If you experience problems, you can
   check whether your desktop has been correctly identified or set an override in
   this plugin's preferences.

For packagers:

 - Cairo-Dock no longer depends on the dbus-glib library (plain GLib is used instead).
 - Additional dependencies: libarchive, libsecret, libevdev (optional, for Wayfire keyboard
   shortcut support), python3-gi (for the DBus plugin).
 - Minimum required GLib version: 2.40.
 - Deprecated plugin: Mono interface (not really used anyway).
 - New stable plugin: Global menu (was considered unstable until now).
 - Removed plugin: gvfs-integration (was linked to *-integration before, moved to core instead).
 - All DE integration plugins (kde-integration, gnome-integration and xfce-integration)
   have been merged together to the new de_integration plugin. You should update
   your packaging accordingly.
 - The X11 sessions only work with gnome-session versions up to 49. If packaging for
   a system that has GNOME 50 or later, you should not build and install these. So far,
   there is no replacement; you should recommend users to switch to Wayland or use one
   of the well-maintained X11 DEs such as Xfce, MATE or Cinnamon and add Cairo-Dock to
   the autostart applications.
   Also note: when building on GNOME up to 49, the CMake script depends on having the
   gnome-session binary and systemd installed. You may need to adjust build deps
   accordingly.


## 3.6.0

Main changes:

 - The biggest change is Wayland support: main features work under select compositors (Wayfire, KWin, Labwc, Cosmic, etc.; unfortunately not under GNOME).
 - Note that Wayland support is still only partial; see our Wiki page for the main limitations: https://github.com/Cairo-Dock/cairo-dock-core/wiki/Wayland-support
 - HiDPI support: the dock now supports high-resolution screens (with integer scale factors), all elements should render without blurriness
 - Reworked the detection of applications, fixing many issues with misidentified apps
 - Weather applet updated, switched to new provider (note: need to re-enter your location as coordinates; a more user-friendly selection is planned for the next release)
 - Many additional bug fixes and updates!
 - Note: the old project website will be discontinued, please refer to our Github Wiki for up-to-date information: https://github.com/Cairo-Dock/cairo-dock-core/wiki and report any problems you find on our Github issues page: https://github.com/Cairo-Dock/cairo-dock-core/issues

Known issues:
 - Wayland support has some limitations; notably, keyboard shortcuts or setting desklet positions does not work. Also, some features only work on specific compositors, or have additional limitations. See our Wiki page for more information: https://github.com/Cairo-Dock/cairo-dock-core/wiki/Wayland-support
 - Several plugins do not work on Wayland and will be automatically disabled, e.g. Xgamma, Screenshot; others will have limited functionality, e.g. Toons, Control from Keyboard.
 - The Weather plugin requires you to manually enter your coordinates to work.
 - See also common issues (and solutions) on our Wiki page: https://github.com/Cairo-Dock/cairo-dock-core/wiki/Troubleshooting




