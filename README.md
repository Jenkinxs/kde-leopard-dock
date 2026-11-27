# Leopard Dock

A Mac OS X Leopard / Snow Leopard–style dock for KDE Plasma 6 on Fedora.

It is a small standalone Qt 6 / QML application. On Wayland it anchors itself to the
bottom of the screen with the `wlr-layer-shell` protocol (via `layer-shell-qt`); on X11
it falls back to a frameless always-on-top window pinned to the bottom centre.

## Features

* Thin, squared-off translucent glass shelf with a slightly receding top plane,
  sharp glass edges, and full-height mirror reflections; icons sit high and
  protrude above the shelf.
* Dock Appearance panel with live sliders for shelf thickness, shelf taper
  (perspective/shape), and icon size.
* Fish-eye magnification that follows the pointer, with Leopard-style name labels.
* Launch bounce animation, shown until the application has started.
* Glowing running indicators below running applications.
* Running applications that are not pinned appear automatically while they
  run; they disappear when they quit, and **Keep in Dock** pins them.
* Left-click a running app to minimize/restore its window; restoring also raises
  and focuses it. Left-click a closed app to launch it. Right-click a running app for **Show**, **New Window**, and
  **Close App** (gracefully closes its windows; falls back to quitting if none
  are found). **New Window** uses the desktop entry’s “new window” action when
  the app provides one.
* Trash can at the right-hand side of the dock.
* “Add Application” browser with search.
* Dock size / magnification / label / appearance / behavior settings, persisted
  in `~/.config/leopard-dockrc` (keys `shelfThickness`, `shelfTaper`, `iconSize`,
  `autoHideMode`, `genieAnimation`).
* **Smart auto-hide** by default: the dock stays visible on the desktop and
  hides while any regular app window is maximized or fullscreen. Never and
  Always modes are also available; when hidden, the bottom screen edge reveals it.
* **Genie minimize/restore** using KWin's Magic Lamp effect, configurable in
  Dock Appearance (it affects KWin’s global minimize animation).
* Autostarts with Plasma via an XDG autostart entry.
* Running detection is process based (`/proc`), including pid tracking for the processes
  the dock itself launched.

## Building

Fedora build dependencies:

```sh
sudo dnf install cmake gcc-c++ rpm-build qt6-qtdeclarative-devel layer-shell-qt-devel kdotool
```

Compile and run from the build tree:

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
./build/leopard-dock
```

## Building the RPM

```sh
mkdir -p ~/rpmbuild/{BUILD,BUILDROOT,RPMS,SOURCES,SPECS,SRPMS}
tar -czf ~/rpmbuild/SOURCES/leopard-dock-ng-1.8.2.tar.gz \
    --transform 's,^leopard-dock,leopard-dock-1.8.2,' \
    --exclude build --exclude '*.tar.gz' leopard-dock
rpmbuild -ba packaging/leopard-dock.spec
sudo dnf install ~/rpmbuild/RPMS/x86_64/leopard-dock-ng-1.8.2-1.fc44.x86_64.rpm
```

The package installs:

* `/usr/bin/leopard-dock`
* a desktop entry and icon
* `/etc/xdg/autostart/leopard-dock-autostart.desktop` (Plasma starts it at login;
  disable it in *System Settings → Autostart* if you prefer to launch it manually).

## Usage

* Left click: launch / bring up the app.
* Right click an icon: open, quit, remove a pinned app, or keep a running app
  permanently in the dock.
* Right click the dock background: add apps, open **Dock Appearance…** to adjust
  shelf thickness/taper, icon size, auto-hide mode (Never/Always/Smart) and the
  genie animation, toggle magnification or labels, reset the dock, or quit.
* Left click the trash can: open the KDE trash in Dolphin.

Settings are stored in `~/.config/leopard-dockrc`. Appearance defaults: shelf
thickness 40% of the icon size (about 22 px at the default 56 px icons), taper 4%,
icon size 56 px. Auto-hide defaults to Smart; the genie animation is on by
default.

## Known limitations

* Window minimize/restore, focus, and close depend on `kdotool` and on KWin
  exposing a matching window class. If no matching window is found, a left-click
  launches the app normally. When several windows are open, each left-click
  toggles one of them and **Close App** closes all of them.
* Smart auto-hide scans regular windows for maximized/fullscreen state. Windows
  on other virtual desktops or monitors are not filtered out in this version.
* The genie animation uses KWin’s Magic Lamp effect, which applies globally to
  KWin minimize animations while enabled.
* Running state is matched by executable name from the desktop file’s `Exec` line and by
  the PIDs the dock launched. Unusual launcher scripts or some Flatpak/Electron apps may
  not get a running dot.
* The dock is placed on the primary screen.
