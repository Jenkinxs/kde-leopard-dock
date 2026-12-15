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
  (perspective/shape), icon size, magnification zoom, and the dock's height
  relative to the screen bottom (including negative values), plus auto-hide and
  minimize-animation controls.
* Fish-eye magnification that follows the pointer, with Leopard-style name
  labels. The glass shelf eases outward in place, only as far as the magnified
  icons need, while the dock surface keeps a fixed size; the zoom amount is
  configurable (130% by default).
* Thick, dashed separator etched into the glass shelf itself between
  applications and the trash can.
* Launch bounce animation, shown until the application has started.
* Glowing running indicators below running applications.
* Running applications that are not pinned appear automatically while they
  run; they disappear when they quit, and **Keep in Dock** pins them.
* Left-click a running app with one window to minimize/restore it; restoring
  also raises and focuses it. If an app has multiple windows, left-clicking its
  icon opens a macOS-style pullout above the dock with a preview card for each
  window; click a card to restore, raise, and focus that window. Minimized
  windows use the app icon placeholder and restore when selected. Left-click a
  closed app to launch it.
* Right-click a running app for **Show**, **Show All Windows**, **New Window**,
  and **Close App** (gracefully closes its windows; falls back to quitting if
  none are found). **New Window** uses the desktop entry’s “new window” action
  when the app provides one.
* Trash can at the right-hand side of the dock.
* “Add Application” browser with search.
* Custom per-app dock icons (right-click → **Change Icon…** / **Reset Icon**).
* Hide any app from the dock (right-click → **Hide from Dock**); hidden apps can
  be restored from **Dock Appearance → Hidden applications** without affecting
  whether they are pinned.
* Dock size / magnification / label / appearance / behavior settings, persisted
  in `~/.config/leopard-dockrc` (keys `shelfThickness`, `shelfTaper`, `iconSize`,
  `autoHideMode`, `genieAnimation`, `minimizeEffect`, `maxScale`, `dockBottomMargin`,
  `hiddenApps`, `customIcons`).
* **Smart auto-hide** by default: the dock stays visible on the desktop and
  hides while any regular app window is maximized or fullscreen. Never and
  Always modes are also available; when hidden, the bottom screen edge reveals it.
* Selectable minimize/restore animation: **Squash** (default, clean window
  edges), **Magic Lamp** genie, or **Off**, in Dock Appearance.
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
tar -czf ~/rpmbuild/SOURCES/leopard-dock-ng-1.11.0.tar.gz \
    --transform 's,^leopard-dock,leopard-dock-1.11.0,' \
    --exclude .git --exclude build --exclude '*.tar.gz' --exclude '*.rpm' leopard-dock
rpmbuild -ba packaging/leopard-dock.spec
sudo dnf install ~/rpmbuild/RPMS/x86_64/leopard-dock-ng-1.11.0-1.fc44.x86_64.rpm
```

The package installs:

* `/usr/bin/leopard-dock`
* a desktop entry and icon
* `/etc/xdg/autostart/leopard-dock-autostart.desktop` (Plasma starts it at login;
  disable it in *System Settings → Autostart* if you prefer to launch it manually).

## Usage

* Left click: launch / bring up the app.
* Right click an icon: show/close/new-window actions, **Show All Windows**,
  keep a running app, hide it from the dock, change or reset its icon, or remove
  a pinned app.
* Right click the dock background: add apps, open **Dock Appearance…** to adjust
  shelf thickness/taper, icon size, magnification zoom, dock height
  (negative values move it lower), auto-hide mode (Never/Always/Smart),
  minimize animation, hidden applications, magnification and labels, reset the
  dock, or quit.
* Left click the trash can: open the KDE trash in Dolphin.

Settings are stored in `~/.config/leopard-dockrc`. Appearance defaults: shelf
thickness 40% of the icon size (about 22 px at the default 56 px icons), taper 4%,
icon size 56 px and magnification zoom 130%. Auto-hide defaults to Smart; the
minimize animation defaults to Squash and the dock height offset is 0 px.

## Version snapshots

Every release is archived under `~/leopard-dock-versions/<version>-<release>/`
(source snapshot plus RPM) and tagged in git (`v1.8.2-1`, `v1.9.0-1`, `v1.10.0-1`, `v1.10.1-1`, `v1.10.2-1`, `v1.10.3-1`, `v1.10.4-1`, `v1.11.0-1`, …).
After building an RPM, save the new version with:

```sh
./packaging/save-version.sh 1.11.0 1
```

## Known limitations

* Window listing, previews, minimize/restore, focus, and close depend on
  `kdotool` and on KWin exposing a matching window class. If no matching window
  is found, a left-click launches the app normally. Window thumbnails use
  KWin’s ScreenShot2 interface; if a capture fails (or the window is minimized)
  the card falls back to the app icon. **Close App** closes all windows of the
  application.
* Smart auto-hide scans regular windows for maximized/fullscreen state. Windows
  on other virtual desktops or monitors are not filtered out in this version.
* Minimize animations use KWin’s global effects. **Squash** is the default
  because Magic Lamp can briefly leave a window outline on some translucent
  applications (for example Konsole); Magic Lamp remains selectable.
* Running state is matched by executable name from the desktop file’s `Exec` line and by
  the PIDs the dock launched. Unusual launcher scripts or some Flatpak/Electron apps may
  not get a running dot.
* The dock is placed on the primary screen.
