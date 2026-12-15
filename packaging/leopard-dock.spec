Name:           leopard-dock-ng
Version:        1.11.0
Release:        1%{?dist}
Summary:        A Mac OS X Leopard-style dock for KDE Plasma

License:        MIT
URL:            https://example.invalid/leopard-dock
Source0:        %{name}-%{version}.tar.gz

Provides:       leopard-dock = %{version}-%{release}
Obsoletes:      leopard-dock < %{version}-%{release}

BuildRequires:  cmake
BuildRequires:  gcc-c++
BuildRequires:  qt6-qtbase-devel
BuildRequires:  qt6-qtdeclarative-devel
BuildRequires:  layer-shell-qt-devel
BuildRequires:  desktop-file-utils

Requires:       qt6-qtbase
Requires:       qt6-qtdeclarative
Requires:       qt6-qtwayland
Requires:       layer-shell-qt
Requires:       breeze-icon-theme
Requires:       hicolor-icon-theme
Requires:       xdg-utils
Requires:       kdotool
Requires:       qt6-qtsvg

%description
Leopard Dock is a standalone dock for KDE Plasma 6 that recreates the look and
feel of the Mac OS X Leopard and Snow Leopard dock: a translucent glass shelf
with live reflections, fish-eye icon magnification, launch bouncing and glowing
running indicators. It anchors to the bottom of the screen using the
wlr-layer-shell protocol on Wayland and falls back to an always-on-top window on
X11.

%prep
%autosetup -n leopard-dock-%{version}

%build
rm -rf redhat-linux-build
%cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_SYSCONFDIR=%{_sysconfdir}
%cmake_build

%install
%cmake_install
desktop-file-validate %{buildroot}%{_datadir}/applications/leopard-dock.desktop
desktop-file-validate %{buildroot}%{_sysconfdir}/xdg/autostart/leopard-dock-autostart.desktop

%files
%{_bindir}/leopard-dock
%{_datadir}/applications/leopard-dock.desktop
%{_datadir}/icons/hicolor/scalable/apps/leopard-dock.svg
%config(noreplace) %{_sysconfdir}/xdg/autostart/leopard-dock-autostart.desktop
%license LICENSE
%doc README.md

%changelog
* Mon Dec 14 2026 T. Jenkins <tjenkins@localhost> - 1.11.0-1
- Add a macOS-style window pullout: clicking an application with multiple
  windows opens a grid of window previews above the dock, and selecting one
  restores, raises, and focuses that window
- Add "Show All Windows" to the application context menu; minimize/restore is
  unchanged for single-window applications
- Capture window thumbnails through KWin's ScreenShot2 interface and use the
  app icon placeholder for minimized windows or failed captures

* Mon Nov 30 2026 T. Jenkins <tjenkins@localhost> - 1.10.4-1
- Disable Qt's QML disk cache so an upgrade cannot keep running QML from an
  older package (this was why the 1.10.3 hover fixes still appeared broken)
- Hide the hover label immediately when its icon or text is invalid

* Mon Nov 30 2026 T. Jenkins <tjenkins@localhost> - 1.10.3-1
- Keep the dock surface height fixed while hovering so the compositor no
  longer stretches the previous frame (visible as vertically stretched icons)
- Suppress the hover label until it has text, preventing a blank rounded square
  from flashing at the edge of the dock

* Mon Nov 30 2026 T. Jenkins <tjenkins@localhost> - 1.10.2-1
- Fix stretching and snapping during rapid hover by growing the glass inside
  the fixed dock surface instead of resizing and recentring the window

* Mon Nov 30 2026 T. Jenkins <tjenkins@localhost> - 1.10.1-1
- Animate the shelf widening and grow it only as far as the magnified icons
  need, instead of reserving width for the maximum zoom

* Mon Nov 30 2026 T. Jenkins <tjenkins@localhost> - 1.10.0-1
- Widen the glass shelf while magnifying instead of clamping icons at its
  edges; lower the default zoom and make it configurable
- Etch the dashed divider into the shelf texture itself
- Allow negative dock heights

* Fri Nov 27 2026 T. Jenkins <tjenkins@localhost> - 1.9.0-1
- Keep magnified icons inside the shelf, add custom per-app icons, hide apps
  from the dock, thick dashed engraved divider, configurable dock height, and
  smarter window selection when minimizing/restoring
- Add selectable minimize animation (Squash default for clean edges, Magic
  Lamp genie optional)

* Thu Nov 19 2026 T. Jenkins <tjenkins@localhost> - 1.8.2-1
- Remove full-width clipped reflection/glare overlays that appeared as a faint
  bar across the glass shelf; soften the remaining icon reflections

* Thu Nov 19 2026 T. Jenkins <tjenkins@localhost> - 1.8.1-1
- Smart auto-hide now also hides for maximized windows, not just fullscreen
- Unminimizing from the dock raises and focuses the restored window

* Tue Nov 17 2026 T. Jenkins <tjenkins@localhost> - 1.8.0-1
- Add Smart auto-hide (Never / Always / Smart) based on the active window's
  fullscreen state
- Add genie minimize/restore animation via KWin's Magic Lamp effect, with
  Off/On configuration in Dock Appearance

* Tue Nov 17 2026 T. Jenkins <tjenkins@localhost> - 1.7.0-1
- Left-click a running app now toggles minimizing/restoring its window
- Right-click running apps offers Show, New Window and Close App; New Window
  uses the desktop entry's "new window" action when available

* Tue Nov 17 2026 T. Jenkins <tjenkins@localhost> - 1.6.0-1
- Left-clicking a running app now closes one of its windows (gracefully, via
  kdotool); right-click "Show" still focuses an existing window, and a closed
  app is launched normally

* Tue Nov 17 2026 T. Jenkins <tjenkins@localhost> - 1.5.0-1
- Activate an application's existing window when clicking a running dock icon
  instead of launching another instance (uses kdotool); falls back to launching
  when no matching window is found

* Tue Nov 17 2026 T. Jenkins <tjenkins@localhost> - 1.4.0-1
- Show running applications that are not pinned in the dock; they disappear
  when they quit, and "Keep in Dock" pins them
- Ignore daemon/tray-only helper processes and the dock itself

* Mon Nov 16 2026 T. Jenkins <tjenkins@localhost> - 1.3.1-1
- Ensure a clean build so the Dock Appearance panel and dynamic layer-shell
  resizing are included in the packaged binary

* Sun Nov 15 2026 T. Jenkins <tjenkins@localhost> - 1.3.0-1
- Add Dock Appearance panel with live shelf thickness, shelf taper and icon
  size controls; thinner default shelf
- Fix dynamic layer-shell surface resizing for magnification and panels

* Sun Nov 15 2026 T. Jenkins <tjenkins@localhost> - 1.2.0-1
- Rename the package to leopard-dock-ng (obsoletes the old leopard-dock)
- Thin, squared-off glass shelf with sharp edges and full-height reflections

* Sun Nov 15 2026 T. Jenkins <tjenkins@localhost> - 1.1.1-1
- Make the shelf a thinner, squared-off glass plane with sharp edges and
  full-height mirror reflections

* Sun Nov 15 2026 T. Jenkins <tjenkins@localhost> - 1.1.0-1
- Add auto-hide, fix launched Qt apps inheriting the layer-shell environment,
  and rebuild the shelf as a translucent 3D glass slab with protruding icons

* Sun Nov 15 2026 T. Jenkins <tjenkins@localhost> - 1.0.0-1
- Initial package
