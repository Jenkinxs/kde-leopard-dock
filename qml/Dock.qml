import QtQuick
import QtQuick.Window
import QtQuick.Dialogs

Window {
    id: win
    visible: false
    color: "transparent"
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.Tool
    title: qsTr("Leopard Dock")

    // ---------------------------------------------------------------- geometry
    readonly property int iconSize: dockConfig.iconSize
    readonly property int gap: Math.max(3, Math.round(iconSize * 0.08))
    readonly property int slot: iconSize + gap
    readonly property int shelfPad: Math.max(16, Math.round(iconSize * 0.55))
    readonly property int sideMargin: Math.max(64, Math.round(iconSize * 1.5))
    readonly property int appCount: appModel.count
    readonly property int sepWidth: Math.max(10, Math.round(iconSize * 0.3))
    readonly property real contentWidth: appCount * slot + sepWidth + iconSize
    readonly property real baseShelfWidth: Math.max(132, contentWidth + 2 * shelfPad)
    readonly property real shelfHeight: Math.max(10, Math.round(iconSize * dockConfig.shelfThickness))
    readonly property int iconBottom: Math.max(4, Math.round(shelfHeight * 0.58))
    readonly property real maxScale: dockConfig.maxScale
    // Extra width added to each side of the shelf while magnifying. The window
    // stays a fixed size (with transparent side margins), so the glass grows
    // in place under the pointer instead of resizing and recentring the
    // surface. It animates so the glass eases out instead of snapping wide.
    property real extraWiden: 0
    Behavior on extraWiden {
        NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
    }
    readonly property real shelfWidth: baseShelfWidth + 2 * extraWiden
    readonly property real bounceHeight: iconSize * 0.42
    readonly property int labelHeight: 22
    readonly property int menuRowHeight: 27
    readonly property int pulloutCardWidth: 150
    readonly property int pulloutThumbHeight: 94
    readonly property int pulloutTitleHeight: 18
    readonly property int pulloutCardHeight: pulloutThumbHeight + pulloutTitleHeight + 2
    readonly property int pulloutGap: 10
    readonly property int pulloutPad: 12
    readonly property int pulloutMaxColumns: 3
    readonly property int pulloutMaxVisibleRows: 3
    readonly property int dotSize: Math.max(3, Math.round(iconSize * 0.065))
    readonly property int pickerFixedWidth: 540
    readonly property int pickerHeight: 470
    readonly property int pickerWidth: Math.min(pickerFixedWidth, requestedWidth - 32)
    readonly property int settingsWidth: 460
    readonly property int hiddenAppsCount: appModel.hiddenApps.length
    readonly property int hiddenAppsHeight: hiddenAppsCount > 0
        ? 28 + Math.min(4, hiddenAppsCount) * 24 : 0
    readonly property int settingsHeight: 504 + hiddenAppsHeight

    readonly property real windowBaseHeight: Math.max(shelfHeight + 8,
                                                      iconSize + iconBottom + 6)

    readonly property int requestedWidth: Math.round(Math.max(baseShelfWidth + 2 * sideMargin,
                                                              pickerOpen ? pickerFixedWidth + 40 : 0,
                                                              settingsOpen ? settingsWidth + 40 : 0,
                                                              pulloutOpen ? pulloutWidth + 40 : 0))
    readonly property int requestedHeight: Math.round(windowBaseHeight + topExtra)

    width: requestedWidth
    height: requestedHeight

    readonly property real shelfX: (width - shelfWidth) / 2
    // Content is centred in the window and does not move as the shelf grows.
    readonly property real layoutLeft: (width - contentWidth) / 2
    readonly property real shelfY: height - shelfHeight
    readonly property real baselineY: height - iconBottom

    // ---------------------------------------------------------------- state
    property bool dockHovered: false
    property real rawPointerX: 0
    readonly property real pointerX: dockController.demoPointerX >= 0 ? dockController.demoPointerX : rawPointerX
    readonly property bool demoHover: dockController.demoPointerX >= 0
    readonly property bool effectiveHovered: !dockController.suppressHover
                                            && (demoHover || dockHovered)
                                            && !menuOpen && !pickerOpen && !settingsOpen && !pulloutOpen

    property bool menuOpen: false
    property bool pickerOpen: false
    property bool settingsOpen: false
    property bool pulloutOpen: false
    property bool pendingForcePullout: false
    property string pulloutDesktopId: ""
    property string pulloutName: ""
    property string pulloutIconSource: ""
    property int pulloutIndex: -1
    property var pulloutWindows: []
    readonly property int pulloutCount: pulloutWindows ? pulloutWindows.length : 0
    readonly property int pulloutColumns: Math.max(1, Math.min(pulloutMaxColumns, pulloutCount))
    readonly property int pulloutRows: pulloutCount > 0 ? Math.ceil(pulloutCount / pulloutColumns) : 1
    readonly property int pulloutVisibleRows: Math.min(pulloutRows, pulloutMaxVisibleRows)
    readonly property real pulloutContentWidth: pulloutColumns * pulloutCardWidth
                                                   + (pulloutColumns - 1) * pulloutGap
    readonly property real pulloutVisibleHeight: pulloutVisibleRows * pulloutCardHeight
                                                 + (pulloutVisibleRows - 1) * pulloutGap
    readonly property real pulloutWidth: pulloutOpen ? pulloutContentWidth + 2 * pulloutPad : 0
    readonly property real pulloutHeight: pulloutOpen ? pulloutVisibleHeight + 2 * pulloutPad : 0
    readonly property real pulloutAnchorX: (pulloutIndex >= 0 && pulloutIndex < itemLayout.length)
                                           ? itemLayout[pulloutIndex].cx : requestedWidth / 2
    readonly property real pulloutX: Math.round(Math.max(8, Math.min(requestedWidth - pulloutWidth - 8,
                                                                      pulloutAnchorX - pulloutWidth / 2)))
    property string iconDialogTarget: ""
    property var menuItems: []
    property real menuWidth: 250
    property real menuHeight: 0
    property real menuX: 0
    property real menuAnchorX: 0
    property int hoveredIndex: -1
    property string hoveredTitle: ""
    property var itemLayout: []
    property real separatorCx: 0
    property real bounceClock: 0
    property var bounceOffsets: []

    readonly property bool autoHideActive: dockConfig.autoHideMode === 1
        || (dockConfig.autoHideMode === 2 && dockController.smartHideActive)

    // Reserve the space needed above the icons at all times. Changing the
    // surface height while hovering makes the compositor stretch the previous
    // frame, which shows up as the icons stretching vertically during rapid
    // hover transitions.
    readonly property real hoverExtra: iconSize * (maxScale - 1) + labelHeight + 26
        + (appModel.anyLaunching ? bounceHeight : 0)
    readonly property real bounceExtra: appModel.anyLaunching ? (bounceHeight + 18) : 0
    readonly property real menuExtra: menuOpen ? (menuHeight + 24) : 0
    readonly property real pickerExtra: pickerOpen ? (pickerHeight + 24) : 0
    readonly property real settingsExtra: settingsOpen ? (settingsHeight + 24) : 0
    readonly property real pulloutExtra: pulloutOpen ? (pulloutHeight + 24) : 0
    readonly property real topExtra: Math.max(0, Math.max(Math.max(hoverExtra, bounceExtra),
                                                          Math.max(Math.max(menuExtra, pickerExtra),
                                                                   Math.max(settingsExtra, pulloutExtra))))

    // ---------------------------------------------------------------- helpers
    function applyAutoHidePolicy() {
        if (!autoHideActive) {
            autoHideTimer.stop()
            dockController.setDockHidden(false)
            return
        }
        if (!dockHovered && !menuOpen && !pickerOpen && !settingsOpen && !pulloutOpen)
            dockController.setDockHidden(true, height)
    }

    function iconSource(iconName) {
        if (!iconName)
            return "image://themeicon/application-x-executable"
        if (iconName.charAt(0) === "/")
            return "file://" + iconName
        if (iconName.startsWith("file:"))
            return iconName
        return "image://themeicon/" + iconName
    }

    // Base (unmagnified) icon centres. The row is laid out in fixed window
    // coordinates; only the glass around it grows while magnifying.
    function baseCenter(i) {
        var left = layoutLeft
        if (i < appCount)
            return left + i * slot + gap / 2 + iconSize / 2
        return left + appCount * slot + sepWidth + iconSize / 2
    }

    function scaleAt(i) {
        if (!effectiveHovered || !dockConfig.magnificationEnabled)
            return 1.0
        var d = Math.abs(pointerX - baseCenter(i))
        var range = slot * 2.9
        if (d >= range)
            return 1.0
        var t = d / range
        var f = 0.5 * (1.0 + Math.cos(Math.PI * t))
        f = Math.pow(f, 1.35)
        return 1.0 + (maxScale - 1.0) * f
    }

    function recomputeLayout(updateWiden) {
        var count = appCount + 1
        var scales = []
        var i
        for (i = 0; i < count; ++i)
            scales.push(scaleAt(i))

        var totalExtra = 0.0
        for (i = 0; i < appCount; ++i)
            totalExtra += slot * (scales[i] - 1.0)
        totalExtra += iconSize * (scales[appCount] - 1.0)

        var left = layoutLeft
        var u = Math.min(1.0, Math.max(0.0, (pointerX - left) / Math.max(1.0, contentWidth)))
        var shift = -totalExtra * u

        var layout = []
        var running = 0.0
        var minRel = Infinity
        var maxRel = -Infinity
        for (i = 0; i < appCount; ++i) {
            var rel = i * slot + gap / 2 + iconSize / 2 + running
                      + slot * (scales[i] - 1.0) / 2.0 + shift
            var cx = left + rel
            layout.push({ cx: cx, scale: scales[i] })
            minRel = Math.min(minRel, rel - iconSize * scales[i] / 2.0)
            maxRel = Math.max(maxRel, rel + iconSize * scales[i] / 2.0)
            running += slot * (scales[i] - 1.0)
        }
        var trashRel = appCount * slot + sepWidth + iconSize / 2.0 + running
                       + iconSize * (scales[appCount] - 1.0) / 2.0 + shift
        var trashCx = left + trashRel
        layout.push({ cx: trashCx, scale: scales[appCount] })
        minRel = Math.min(minRel, trashRel - iconSize * scales[appCount] / 2.0)
        maxRel = Math.max(maxRel, trashRel + iconSize * scales[appCount] / 2.0)
        itemLayout = layout
        separatorCx = left + appCount * slot + sepWidth / 2.0 + running + shift

        if (updateWiden !== false) {
            var target = 0.0
            if (baseShelfWidth > 0 && effectiveHovered && dockConfig.magnificationEnabled) {
                // The shelf grows only as far as needed to keep the magnified
                // icons off its edges (2 px inset). The left term covers icons
                // overhanging the left edge; the right term covers the rest.
                target = Math.max(0.0,
                    2.0 - shelfPad - minRel,
                    shelfPad + maxRel - baseShelfWidth + 2.0)
                // Never grow past the transparent margin already reserved for
                // the dock surface; that keeps the window itself fixed.
                target = Math.min(target, Math.max(0.0, sideMargin - 8.0))
            }
            if (Math.abs(target - extraWiden) > 0.05)
                extraWiden = target
        }

        recomputeHovered()
    }

    function recomputeHovered() {
        if (!effectiveHovered) {
            hoveredIndex = -1
            hoveredTitle = ""
            return
        }
        var best = -1
        var bestD = slot * 0.85
        for (var i = 0; i < appCount; ++i) {
            var d = Math.abs(pointerX - baseCenter(i))
            if (d < bestD) {
                bestD = d
                best = i
            }
        }
        var dTrash = Math.abs(pointerX - baseCenter(appCount))
        if (dTrash < bestD)
            best = appCount
        hoveredIndex = best
        hoveredTitle = best < 0 ? "" : (best < appCount ? appModel.nameAt(best) : qsTr("Trash"))
    }

    function menuHeightFor(items) {
        var h = 12
        for (var i = 0; i < items.length; ++i)
            h += items[i].separator ? 8 : menuRowHeight
        return h
    }

    function closeMenu() {
        menuOpen = false
    }

    function closePullout() {
        if (!pulloutOpen)
            return
        pulloutOpen = false
        pulloutWindows = []
        pulloutDesktopId = ""
        pendingForcePullout = false
        if (autoHideActive && !dockHovered)
            autoHideTimer.start()
    }

    function openPullout(desktopId, windows) {
        if (!windows || windows.length === 0) {
            closePullout()
            return
        }
        menuOpen = false
        pickerOpen = false
        settingsOpen = false
        var index = -1
        for (var i = 0; i < appCount; ++i) {
            if (appModel.desktopIdAt(i) === desktopId) {
                index = i
                break
            }
        }
        pulloutDesktopId = desktopId
        pulloutIndex = index
        pulloutName = index >= 0 ? appModel.nameAt(index) : ""
        pulloutIconSource = index >= 0 ? iconSource(appModel.iconAt(index)) : iconSource("")
        pulloutWindows = windows
        pulloutOpen = true
        autoHideTimer.stop()
        pulloutCloseTimer.stop()
        dockController.setDockHidden(false)
    }

    function handleWindowsReady(desktopId, windows) {
        var force = pendingForcePullout
        pendingForcePullout = false
        if (force) {
            if (windows && windows.length > 0)
                openPullout(desktopId, windows)
            else
                appModel.toggleApp(desktopId)
            return
        }
        if (windows && windows.length > 1)
            openPullout(desktopId, windows)
        else {
            closePullout()
            appModel.toggleApp(desktopId)
        }
    }

    function handleAppClick(index, desktopId, running) {
        if (pulloutOpen && pulloutDesktopId === desktopId) {
            closePullout()
            return
        }
        closePullout()
        closeMenu()
        closeSettings()
        closePicker()
        if (!running) {
            appModel.toggleApp(desktopId)
            return
        }
        pendingForcePullout = false
        appModel.requestWindows(desktopId, false)
    }

    function openDockMenu(anchorX) {
        closePullout()
        pickerOpen = false
        settingsOpen = false
        menuItems = [
            { text: qsTr("Add Application…"), action: "picker" },
            { text: qsTr("Dock Appearance…"), action: "settings" },
            { separator: true },
            { text: qsTr("Small Dock"), action: "size:40", checked: iconSize === 40 },
            { text: qsTr("Medium Dock"), action: "size:56", checked: iconSize === 56 },
            { text: qsTr("Large Dock"), action: "size:72", checked: iconSize === 72 },
            { text: qsTr("Extra Large Dock"), action: "size:88", checked: iconSize === 88 },
            { text: qsTr("Magnification"), action: "toggle:magnification",
              checked: dockConfig.magnificationEnabled },
            { text: qsTr("Show Labels"), action: "toggle:labels",
              checked: dockConfig.labelsEnabled },
            { separator: true },
            { text: qsTr("Reset Dock to Defaults"), action: "reset" },
            { text: qsTr("Quit Leopard Dock"), action: "quit" }
        ]
        menuAnchorX = anchorX
        menuWidth = 250
        menuHeight = menuHeightFor(menuItems)
        menuX = Math.max(6, Math.min(requestedWidth - menuWidth - 6, anchorX - menuWidth / 2))
        menuOpen = true
    }

    function reopenDockMenu() {
        openDockMenu(menuAnchorX)
    }

    function openIconMenu(index) {
        closePullout()
        var desktopId = appModel.desktopIdAt(index)
        var name = appModel.nameAt(index)
        var items = []
        var running = appModel.isRunningAt(index)
        items.push({ text: running ? qsTr("Show “%1”").arg(name)
                                   : qsTr("Open “%1”").arg(name),
                     action: "launch:" + desktopId })
        if (running) {
            items.push({ text: qsTr("Show All Windows"), action: "windows:" + desktopId })
            items.push({ text: qsTr("New Window"), action: "newwindow:" + desktopId })
            items.push({ text: qsTr("Close “%1”").arg(name), action: "close:" + desktopId })
        }
        items.push({ separator: true })
        if (appModel.isPinnedAt(index))
            items.push({ text: qsTr("Remove from Dock"), action: "remove:" + desktopId })
        else
            items.push({ text: qsTr("Keep in Dock"), action: "add:" + desktopId })
        items.push({ text: qsTr("Hide from Dock"), action: "hide:" + desktopId })
        items.push({ text: qsTr("Change Icon…"), action: "changeicon:" + desktopId })
        if (appModel.hasCustomIcon(desktopId))
            items.push({ text: qsTr("Reset Icon"), action: "reseticon:" + desktopId })
        items.push({ separator: true })
        items.push({ text: qsTr("Dock Settings…"), action: "settings" })
        var anchorX = (index < itemLayout.length) ? itemLayout[index].cx : requestedWidth / 2
        menuAnchorX = anchorX
        menuItems = items
        menuWidth = 250
        menuHeight = menuHeightFor(items)
        menuX = Math.max(6, Math.min(requestedWidth - menuWidth - 6, anchorX - menuWidth / 2))
        menuOpen = true
        pickerOpen = false
    }

    function openTrashMenu() {
        closePullout()
        var items = [
            { text: qsTr("Open Trash"), action: "trash.open" },
            { separator: true },
            { text: qsTr("Dock Settings…"), action: "dockmenu" }
        ]
        var anchorX = (appCount < itemLayout.length) ? itemLayout[appCount].cx : requestedWidth / 2
        menuAnchorX = anchorX
        menuItems = items
        menuWidth = 250
        menuHeight = menuHeightFor(items)
        menuX = Math.max(6, Math.min(requestedWidth - menuWidth - 6, anchorX - menuWidth / 2))
        menuOpen = true
        pickerOpen = false
        settingsOpen = false
    }

    function activateMenu(item) {
        var action = item.action
        if (action === "picker") {
            openPicker()
        } else if (action === "settings") {
            openSettings()
        } else if (action === "quit") {
            closeMenu()
            dockController.quitDock()
        } else if (action === "reset") {
            closeMenu()
            appModel.resetDefaults()
        } else if (action === "trash.open") {
            closeMenu()
            dockController.openTrash()
        } else if (action === "dockmenu") {
            openDockMenu(requestedWidth / 2)
        } else if (action === "toggle:magnification") {
            dockConfig.magnificationEnabled = !dockConfig.magnificationEnabled
            reopenDockMenu()
        } else if (action === "toggle:labels") {
            dockConfig.labelsEnabled = !dockConfig.labelsEnabled
            reopenDockMenu()
        } else if (action.indexOf("size:") === 0) {
            dockConfig.iconSize = parseInt(action.substring(5))
            reopenDockMenu()
        } else if (action.indexOf("launch:") === 0) {
            closeMenu()
            appModel.launchApp(action.substring(7))
        } else if (action.indexOf("quit:") === 0) {
            closeMenu()
            appModel.quitApp(action.substring(5))
        } else if (action.indexOf("close:") === 0) {
            closeMenu()
            appModel.closeApp(action.substring(6))
        } else if (action.indexOf("newwindow:") === 0) {
            closeMenu()
            appModel.launchNewWindow(action.substring(10))
        } else if (action.indexOf("windows:") === 0) {
            closeMenu()
            win.pendingForcePullout = true
            appModel.requestWindows(action.substring(8), true)
        } else if (action.indexOf("remove:") === 0) {
            closeMenu()
            appModel.removeApp(action.substring(7))
        } else if (action.indexOf("add:") === 0) {
            closeMenu()
            appModel.addApp(action.substring(4))
        } else if (action.indexOf("hide:") === 0) {
            closeMenu()
            appModel.hideApp(action.substring(5))
        } else if (action.indexOf("changeicon:") === 0) {
            win.iconDialogTarget = action.substring(11)
            closeMenu()
            Qt.callLater(function() { iconDialog.open() })
        } else if (action.indexOf("reseticon:") === 0) {
            closeMenu()
            appModel.resetCustomIcon(action.substring(10))
        }
    }

    function openSettings() {
        closePullout()
        menuOpen = false
        pickerOpen = false
        settingsOpen = true
        autoHideTimer.stop()
        dockController.setDockHidden(false)
    }

    function closeSettings() {
        if (!settingsOpen)
            return
        settingsOpen = false
        if (autoHideActive && !dockHovered)
            autoHideTimer.start()
    }

    function openPicker() {
        closePullout()
        menuOpen = false
        settingsOpen = false
        pickerOpen = true
        allAppsProxy.query = ""
        searchInput.text = ""
        dockController.setMenuKeyboardActive(true)
        Qt.callLater(function() { searchInput.forceActiveFocus() })
    }

    function closePicker() {
        if (!pickerOpen)
            return
        pickerOpen = false
        dockController.setMenuKeyboardActive(false)
        if (autoHideActive && !dockHovered)
            autoHideTimer.start()
    }

    // ---------------------------------------------------------------- content
    Item {
        id: rootItem
        anchors.fill: parent

        HoverHandler {
            id: dockHoverHandler
            onHoveredChanged: {
                win.dockHovered = hovered
                if (hovered) {
                    menuCloseTimer.stop()
                    pulloutCloseTimer.stop()
                    autoHideTimer.stop()
                    dockController.setDockHidden(false)
                } else {
                    if (win.menuOpen)
                        menuCloseTimer.start()
                    if (win.pulloutOpen)
                        pulloutCloseTimer.start()
                    if (win.autoHideActive && !win.pickerOpen && !win.settingsOpen)
                        autoHideTimer.start()
                }
            }
            onPointChanged: win.rawPointerX = point.position.x
        }

        Timer {
            id: autoHideTimer
            interval: 650
            onTriggered: {
                if (win.autoHideActive && !win.dockHovered && !win.menuOpen
                        && !win.pickerOpen && !win.settingsOpen && !win.pulloutOpen)
                    dockController.setDockHidden(true, win.height)
            }
        }

        Timer {
            interval: 2600
            running: dockConfig.autoHideMode === 1
            onTriggered: {
                if (win.autoHideActive && !win.dockHovered && !win.menuOpen
                        && !win.pickerOpen && !win.settingsOpen && !win.pulloutOpen)
                    dockController.setDockHidden(true, win.height)
            }
        }

        Timer {
            id: menuCloseTimer
            interval: 300
            onTriggered: {
                if (!win.dockHovered)
                    win.closeMenu()
            }
        }

        Timer {
            id: pulloutCloseTimer
            interval: 350
            onTriggered: {
                if (!win.dockHovered)
                    win.closePullout()
            }
        }

        Timer {
            interval: 16
            repeat: true
            running: appModel.anyLaunching
            onTriggered: {
                win.bounceClock += 0.016
                var period = 0.62
                var t = (win.bounceClock % period) / period
                var value = Math.sin(Math.PI * t) * win.bounceHeight
                var offsets = []
                for (var i = 0; i < win.appCount; ++i)
                    offsets.push(appModel.isLaunchingAt(i) ? value : 0)
                win.bounceOffsets = offsets
            }
        }

        MouseArea {
            id: backgroundMouse
            anchors.fill: parent
            z: -10
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            onClicked: (mouse) => {
                if (win.pulloutOpen) {
                    win.closePullout()
                    return
                }
                if (win.settingsOpen) {
                    win.closeSettings()
                    return
                }
                if (win.pickerOpen) {
                    win.closePicker()
                    return
                }
                if (win.menuOpen) {
                    win.closeMenu()
                    return
                }
                if (mouse.button === Qt.RightButton)
                    win.openDockMenu(mouse.x)
            }
        }

        // ---- glass shelf -------------------------------------------------
        Item {
            id: shelfLayer
            x: win.shelfX
            y: win.shelfY
            width: win.shelfWidth
            height: win.shelfHeight
            z: 0

            readonly property real lipHeight: Math.max(4, Math.round(height * 0.22))
            readonly property real frontY: height - lipHeight
            readonly property real backInset: Math.min(80, Math.max(0, width * dockConfig.shelfTaper))
            readonly property real grooveX: win.separatorCx - win.shelfX
            readonly property real grooveWidth: Math.max(6, Math.round(win.iconSize * 0.11))

            onGrooveXChanged: {
                shelfBack.requestPaint()
                shelfFront.requestPaint()
            }
            onGrooveWidthChanged: {
                shelfBack.requestPaint()
                shelfFront.requestPaint()
            }

            // Dashed groove cut into the glass itself. Both canvases call this
            // with the slice they paint (top plane / front face) so the marks
            // live in the shelf texture rather than floating above the icons.
            function paintGroove(ctx, top, bottom) {
                var x = grooveX
                var w = grooveWidth
                if (!isFinite(x) || x - w / 2 < 2 || x + w / 2 > width - 2)
                    return
                var H = height
                var dash = Math.max(5, Math.round(H * 0.16))
                var gap = Math.max(4, Math.round(H * 0.12))
                var left = Math.round(x - w / 2)
                for (var y0 = 0; y0 < H; y0 += dash + gap) {
                    var y = Math.max(y0, top)
                    var yEnd = Math.min(y0 + dash, bottom)
                    if (yEnd <= y)
                        continue
                    var shade = ctx.createLinearGradient(left, 0, left + w, 0)
                    shade.addColorStop(0.00, "rgba(16,22,28,0.30)")
                    shade.addColorStop(0.32, "rgba(4,8,12,0.44)")
                    shade.addColorStop(0.70, "rgba(8,12,16,0.34)")
                    shade.addColorStop(1.00, "rgba(255,255,255,0.34)")
                    ctx.fillStyle = shade
                    ctx.fillRect(left, y, w, yEnd - y)
                    ctx.fillStyle = "rgba(0,0,0,0.18)"
                    ctx.fillRect(left, y, 1, yEnd - y)
                    ctx.fillStyle = "rgba(255,255,255,0.40)"
                    ctx.fillRect(left + w - 1, y, 1, yEnd - y)
                }
            }

            // Soft ambient shadow. Sharp-edged to match the slab.
            Rectangle {
                anchors.fill: parent
                anchors.margins: -8
                color: "#0e000000"
            }
            Rectangle {
                anchors.fill: parent
                anchors.margins: -3
                color: "#16000000"
            }

            // Receding top plane: a thin, sharp-edged trapezoid.
            Canvas {
                id: shelfBack
                anchors.fill: parent

                onPaint: {
                    var ctx = getContext("2d")
                    var W = width
                    var H = height
                    var inset = shelfLayer.backInset
                    var frontY = shelfLayer.frontY

                    ctx.clearRect(0, 0, W, H)
                    ctx.lineJoin = "miter"

                    function planePath() {
                        ctx.beginPath()
                        ctx.moveTo(inset, 0)
                        ctx.lineTo(W - inset, 0)
                        ctx.lineTo(W, frontY)
                        ctx.lineTo(0, frontY)
                        ctx.closePath()
                    }

                    planePath()
                    var plane = ctx.createLinearGradient(0, 0, 0, frontY)
                    plane.addColorStop(0.00, "rgba(214,224,235,0.66)")
                    plane.addColorStop(0.15, "rgba(192,202,213,0.60)")
                    plane.addColorStop(0.60, "rgba(160,170,181,0.56)")
                    plane.addColorStop(1.00, "rgba(132,142,153,0.58)")
                    ctx.fillStyle = plane
                    ctx.fill()

                    ctx.save()
                    planePath()
                    ctx.clip()

                    ctx.strokeStyle = "rgba(255,255,255,0.20)"
                    ctx.lineWidth = 14
                    ctx.beginPath()
                    ctx.moveTo(inset, 0)
                    ctx.lineTo(0, frontY)
                    ctx.stroke()
                    ctx.beginPath()
                    ctx.moveTo(W - inset, 0)
                    ctx.lineTo(W, frontY)
                    ctx.stroke()

                    ctx.strokeStyle = "rgba(255,255,255,0.55)"
                    ctx.lineWidth = 1.4
                    ctx.beginPath()
                    ctx.moveTo(inset, 0)
                    ctx.lineTo(0, frontY)
                    ctx.stroke()
                    ctx.beginPath()
                    ctx.moveTo(W - inset, 0)
                    ctx.lineTo(W, frontY)
                    ctx.stroke()

                    var rim = ctx.createLinearGradient(0, 0, 0, 10)
                    rim.addColorStop(0.00, "rgba(255,255,255,0.65)")
                    rim.addColorStop(1.00, "rgba(255,255,255,0)")
                    ctx.fillStyle = rim
                    ctx.fillRect(inset, 0, W - 2 * inset, 9)
                    ctx.fillStyle = "rgba(255,255,255,0.85)"
                    ctx.fillRect(inset, 0, W - 2 * inset, 1)
                    ctx.fillStyle = "rgba(10,14,18,0.16)"
                    ctx.fillRect(inset, 2, W - 2 * inset, 1)

                    var endShade = ctx.createLinearGradient(0, 0, Math.max(18, inset), 0)
                    endShade.addColorStop(0.0, "rgba(20,26,34,0.18)")
                    endShade.addColorStop(1.0, "rgba(20,26,34,0)")
                    ctx.fillStyle = endShade
                    ctx.fillRect(0, 0, Math.max(18, inset), frontY)
                    var endShadeR = ctx.createLinearGradient(W, 0, W - Math.max(18, inset), 0)
                    endShadeR.addColorStop(0.0, "rgba(20,26,34,0.18)")
                    endShadeR.addColorStop(1.0, "rgba(20,26,34,0)")
                    ctx.fillStyle = endShadeR
                    ctx.fillRect(W - Math.max(18, inset), 0, Math.max(18, inset), frontY)

                    ctx.fillStyle = "rgba(0,0,0,0.16)"
                    ctx.fillRect(0, frontY - 2, W, 2)
                    ctx.fillStyle = "rgba(255,255,255,0.55)"
                    ctx.fillRect(0, frontY - 1, W, 1)

                    shelfLayer.paintGroove(ctx, 0, frontY)

                    ctx.restore()
                }

                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()
                Component.onCompleted: requestPaint()
            }

            Item {
                anchors.fill: parent
                clip: true

                Repeater {
                    model: appModel
                    delegate: Image {
                        readonly property var le: (index < win.itemLayout.length) ? win.itemLayout[index] : null
                        source: win.iconSource(model.iconName)
                        asynchronous: false
                        smooth: true
                        sourceSize.width: 256
                        sourceSize.height: 256
                        width: le ? win.iconSize * le.scale : win.iconSize
                        height: width * 0.85
                        mirrorVertically: true
                        x: le ? le.cx - width / 2 - win.shelfX : 0
                        y: win.baselineY - win.shelfY + 1
                        opacity: 0.32
                    }
                }

                Image {
                    readonly property var le: (win.appCount < win.itemLayout.length) ? win.itemLayout[win.appCount] : null
                    source: win.iconSource("user-trash")
                    asynchronous: false
                    smooth: true
                    sourceSize.width: 256
                    sourceSize.height: 256
                    width: le ? win.iconSize * le.scale : win.iconSize
                    height: width * 0.85
                    mirrorVertically: true
                    x: le ? le.cx - width / 2 - win.shelfX : 0
                    y: win.baselineY - win.shelfY + 1
                    opacity: 0.32
                }

            }

            Canvas {
                id: shelfFront
                anchors.fill: parent

                onPaint: {
                    var ctx = getContext("2d")
                    var W = width
                    var H = height
                    var frontY = shelfLayer.frontY
                    var inset = shelfLayer.backInset

                    ctx.clearRect(0, 0, W, H)
                    ctx.lineJoin = "miter"

                    function facePath() {
                        ctx.beginPath()
                        ctx.moveTo(0, frontY)
                        ctx.lineTo(W, frontY)
                        ctx.lineTo(W, H)
                        ctx.lineTo(0, H)
                        ctx.closePath()
                    }

                    function silhouettePath() {
                        ctx.beginPath()
                        ctx.moveTo(inset, 0)
                        ctx.lineTo(W - inset, 0)
                        ctx.lineTo(W, frontY)
                        ctx.lineTo(W, H)
                        ctx.lineTo(0, H)
                        ctx.lineTo(0, frontY)
                        ctx.closePath()
                    }

                    facePath()
                    var face = ctx.createLinearGradient(0, frontY, 0, H)
                    face.addColorStop(0.00, "rgba(235,241,248,0.70)")
                    face.addColorStop(0.12, "rgba(206,215,225,0.62)")
                    face.addColorStop(0.38, "rgba(166,176,187,0.56)")
                    face.addColorStop(0.70, "rgba(128,138,149,0.60)")
                    face.addColorStop(0.92, "rgba(99,109,120,0.68)")
                    face.addColorStop(1.00, "rgba(84,94,105,0.78)")
                    ctx.fillStyle = face
                    ctx.fill()

                    ctx.save()
                    facePath()
                    ctx.clip()

                    ctx.fillStyle = "rgba(255,255,255,0.85)"
                    ctx.fillRect(0, frontY, W, 1)
                    ctx.fillStyle = "rgba(0,0,0,0.30)"
                    ctx.fillRect(0, frontY + 1, W, 1)
                    var bevel = ctx.createLinearGradient(0, frontY + 2, 0, frontY + 6)
                    bevel.addColorStop(0.0, "rgba(255,255,255,0.32)")
                    bevel.addColorStop(1.0, "rgba(255,255,255,0)")
                    ctx.fillStyle = bevel
                    ctx.fillRect(0, frontY + 2, W, 4)

                    var sweep = ctx.createLinearGradient(0, frontY + 5, 0, H)
                    sweep.addColorStop(0.0, "rgba(0,0,0,0.08)")
                    sweep.addColorStop(0.55, "rgba(255,255,255,0.10)")
                    sweep.addColorStop(1.0, "rgba(255,255,255,0)")
                    ctx.fillStyle = sweep
                    ctx.fillRect(0, frontY + 5, W, Math.max(2, H - frontY - 6))

                    ctx.fillStyle = "rgba(0,0,0,0.35)"
                    ctx.fillRect(0, H - 2, W, 1)
                    ctx.fillStyle = "rgba(255,255,255,0.45)"
                    ctx.fillRect(0, H - 1, W, 1)

                    shelfLayer.paintGroove(ctx, frontY, H)

                    ctx.restore()

                    ctx.save()
                    silhouettePath()
                    ctx.clip()

                    ctx.strokeStyle = "rgba(255,255,255,0.50)"
                    ctx.lineWidth = 1.2
                    ctx.beginPath()
                    ctx.moveTo(inset, 0)
                    ctx.lineTo(0, frontY)
                    ctx.stroke()
                    ctx.beginPath()
                    ctx.moveTo(W - inset, 0)
                    ctx.lineTo(W, frontY)
                    ctx.stroke()

                    ctx.fillStyle = "rgba(255,255,255,0.85)"
                    ctx.fillRect(inset, 0, W - 2 * inset, 1)
                    ctx.restore()

                    silhouettePath()
                    ctx.strokeStyle = "rgba(0,0,0,0.22)"
                    ctx.lineWidth = 2.2
                    ctx.stroke()
                    silhouettePath()
                    ctx.strokeStyle = "rgba(255,255,255,0.45)"
                    ctx.lineWidth = 1
                    ctx.stroke()
                }

                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()
                Component.onCompleted: requestPaint()
            }
        }

        // ---- app icons ----------------------------------------------------
        Item {
            id: iconsLayer
            anchors.fill: parent
            z: 5

            Repeater {
                model: appModel
                delegate: Item {
                    id: iconItem
                    readonly property var le: (index >= 0 && index < win.itemLayout.length) ? win.itemLayout[index] : null

                    width: win.iconSize
                    height: win.iconSize
                    x: le ? le.cx - width / 2 : 0
                    y: win.height - win.iconBottom - height - (win.bounceOffsets[index] || 0)
                    transform: Scale {
                        origin.x: iconItem.width / 2
                        origin.y: iconItem.height
                        xScale: iconItem.le ? iconItem.le.scale : 1
                        yScale: iconItem.le ? iconItem.le.scale : 1
                    }

                    Image {
                        anchors.fill: parent
                        source: win.iconSource(model.iconName)
                        sourceSize.width: 256
                        sourceSize.height: 256
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                        asynchronous: false
                    }

                    MouseArea {
                        anchors.fill: parent
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        onClicked: (mouse) => {
                            if (mouse.button === Qt.RightButton) {
                                win.openIconMenu(index)
                            } else {
                                win.handleAppClick(index, model.desktopId, model.running)
                            }
                        }
                    }

                }
            }
        }

        // ---- trash --------------------------------------------------------
        Item {
            id: trashItem
            readonly property var le: (win.appCount < win.itemLayout.length) ? win.itemLayout[win.appCount] : null
            width: win.iconSize
            height: win.iconSize
            x: le ? le.cx - width / 2 : 0
            y: win.height - win.iconBottom - height
            z: 5
            transform: Scale {
                origin.x: trashItem.width / 2
                origin.y: trashItem.height
                xScale: trashItem.le ? trashItem.le.scale : 1
                yScale: trashItem.le ? trashItem.le.scale : 1
            }

            Image {
                anchors.fill: parent
                source: win.iconSource("user-trash")
                sourceSize.width: 256
                sourceSize.height: 256
                fillMode: Image.PreserveAspectFit
                smooth: true
                asynchronous: false
            }

            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onClicked: (mouse) => {
                    if (mouse.button === Qt.RightButton) {
                        win.openTrashMenu()
                    } else {
                        win.closePullout()
                        win.closeMenu()
                        win.closeSettings()
                        dockController.openTrash()
                    }
                }
            }
        }

        // ---- running indicators ------------------------------------------
        Item {
            anchors.fill: parent
            z: 6

            Repeater {
                model: appModel
                delegate: Item {
                    readonly property var le: (index < win.itemLayout.length) ? win.itemLayout[index] : null
                    visible: model.running
                    width: win.dotSize * 3
                    height: win.dotSize * 3
                    x: le ? le.cx - width / 2 : 0
                    y: win.height - win.iconBottom + 4 - height / 2

                    Rectangle {
                        anchors.centerIn: parent
                        width: win.dotSize * 2.6
                        height: width
                        radius: width / 2
                        color: "#30ffffff"
                    }
                    Rectangle {
                        anchors.centerIn: parent
                        width: win.dotSize * 1.7
                        height: width
                        radius: width / 2
                        color: "#88ffffff"
                    }
                    Rectangle {
                        anchors.centerIn: parent
                        width: win.dotSize
                        height: width
                        radius: width / 2
                        color: "#ffffffff"
                    }
                }
            }
        }

        // ---- hover label --------------------------------------------------
        Rectangle {
            id: hoverLabel
            readonly property var entry: (win.hoveredIndex >= 0 && win.hoveredIndex < win.itemLayout.length)
                                         ? win.itemLayout[win.hoveredIndex] : null
            readonly property real iconScale: entry ? entry.scale : 1

            visible: opacity > 0.01 && win.hoveredIndex >= 0
                     && win.hoveredTitle.length > 0 && labelText.implicitWidth > 0
            opacity: (win.effectiveHovered && win.hoveredIndex >= 0
                      && win.hoveredTitle.length > 0 && dockConfig.labelsEnabled) ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 90 } }

            width: Math.min(220, labelText.implicitWidth + 22)
            height: win.labelHeight
            x: entry ? Math.max(6, Math.min(win.width - width - 6, entry.cx - width / 2)) : 0
            y: win.height - win.iconBottom - win.iconSize * iconScale - height - 10
               - ((win.hoveredIndex >= 0 && win.hoveredIndex < win.appCount)
                  ? (win.bounceOffsets[win.hoveredIndex] || 0) : 0)
            z: 8
            radius: 6
            color: "#e61b1d21"
            border.width: 1
            border.color: "#4dffffff"

            Rectangle {
                anchors.top: parent.top
                anchors.topMargin: 1
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - 2
                height: Math.max(4, parent.height * 0.5)
                radius: 5
                gradient: Gradient {
                    GradientStop { position: 0.0; color: "#30ffffff" }
                    GradientStop { position: 1.0; color: "#00ffffff" }
                }
            }

            Text {
                id: labelText
                anchors.centerIn: parent
                width: Math.min(198, implicitWidth)
                text: win.hoveredTitle
                color: "white"
                font.pixelSize: 12
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignHCenter
            }
        }

        // ---- context menu -------------------------------------------------
        Rectangle {
            id: menuPanel
            visible: win.menuOpen
            z: 20
            width: win.menuWidth
            height: win.menuHeight
            x: win.menuX
            y: win.requestedHeight - win.windowBaseHeight - win.menuHeight - 12
            radius: 9
            color: "#f01b1d22"
            border.width: 1
            border.color: "#5affffff"

            Rectangle {
                anchors.top: parent.top
                anchors.topMargin: 1
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - 2
                height: 24
                radius: 8
                gradient: Gradient {
                    GradientStop { position: 0.0; color: "#28ffffff" }
                    GradientStop { position: 1.0; color: "#00ffffff" }
                }
            }

            Column {
                anchors.fill: parent
                anchors.margins: 6

                Repeater {
                    model: win.menuItems
                    delegate: Item {
                        id: menuRow
                        width: menuPanel.width - 12
                        height: modelData.separator === true ? 8 : win.menuRowHeight

                        Rectangle {
                            visible: modelData.separator === true
                            width: parent.width - 14
                            height: 1
                            anchors.centerIn: parent
                            color: "#40ffffff"
                        }

                        Rectangle {
                            visible: modelData.separator !== true
                            anchors.fill: parent
                            radius: 5
                            color: (menuRowMouse.containsMouse && modelData.enabled !== false)
                                   ? "#3b7ce2" : "transparent"
                        }

                        Text {
                            visible: modelData.separator !== true
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            verticalAlignment: Text.AlignVCenter
                            text: (modelData.checked ? "✓  " : "") + modelData.text
                            color: modelData.enabled === false ? "#77ffffff" : "#ffffffff"
                            font.pixelSize: 13
                            elide: Text.ElideRight
                        }

                        MouseArea {
                            id: menuRowMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            enabled: modelData.separator !== true && modelData.enabled !== false
                            onClicked: win.activateMenu(modelData)
                        }
                    }
                }
            }
        }

        // ---- window pullout (Dock Exposé style) ---------------------------
        Rectangle {
            id: pulloutPanel
            visible: win.pulloutOpen
            z: 25
            width: win.pulloutWidth
            height: win.pulloutHeight
            x: win.pulloutX
            y: win.requestedHeight - win.windowBaseHeight - win.pulloutHeight - 12
            radius: 12
            color: "#f21b1d20"
            border.width: 1
            border.color: "#5affffff"

            Rectangle {
                anchors.top: parent.top
                anchors.topMargin: 1
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - 2
                height: 24
                radius: 11
                gradient: Gradient {
                    GradientStop { position: 0.0; color: "#2cffffff" }
                    GradientStop { position: 1.0; color: "#00ffffff" }
                }
            }

            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onClicked: (mouse) => {}
            }

            Flickable {
                id: pulloutFlick
                x: win.pulloutPad
                y: win.pulloutPad
                width: win.pulloutContentWidth
                height: win.pulloutVisibleHeight
                contentWidth: width
                contentHeight: pulloutFlow.implicitHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                interactive: contentHeight > height

                Flow {
                    id: pulloutFlow
                    width: pulloutFlick.width
                    spacing: win.pulloutGap

                    Repeater {
                        model: win.pulloutWindows
                        delegate: Item {
                            id: windowCard
                            width: win.pulloutCardWidth
                            height: win.pulloutCardHeight
                            readonly property bool activeWindow: modelData.active === true
                            readonly property bool minimizedWindow: modelData.minimized === true
                            readonly property bool hasThumb: modelData.thumbnail !== undefined
                                                           && modelData.thumbnail !== ""

                            Rectangle {
                                id: thumbFrame
                                width: parent.width
                                height: win.pulloutThumbHeight
                                radius: 7
                                color: "#101216"
                                border.width: (windowCard.activeWindow || cardMouse.containsMouse) ? 2 : 1
                                border.color: windowCard.activeWindow ? "#88a8d8ff"
                                            : (cardMouse.containsMouse ? "#88ffffff" : "#44ffffff")
                                clip: true

                                Image {
                                    anchors.fill: parent
                                    anchors.margins: windowCard.hasThumb ? 1 : 16
                                    source: windowCard.hasThumb ? modelData.thumbnail : win.pulloutIconSource
                                    sourceSize.width: 320
                                    sourceSize.height: 220
                                    fillMode: Image.PreserveAspectFit
                                    smooth: true
                                    asynchronous: true
                                }

                                Rectangle {
                                    visible: windowCard.minimizedWindow
                                    anchors.right: parent.right
                                    anchors.bottom: parent.bottom
                                    anchors.margins: 5
                                    width: minimizedText.implicitWidth + 12
                                    height: 17
                                    radius: 4
                                    color: "#cc000000"
                                    border.width: 1
                                    border.color: "#33ffffff"

                                    Text {
                                        id: minimizedText
                                        anchors.centerIn: parent
                                        text: qsTr("Minimized")
                                        color: "#d8ffffff"
                                        font.pixelSize: 9
                                    }
                                }
                            }

                            Text {
                                y: win.pulloutThumbHeight + 3
                                width: parent.width
                                height: win.pulloutTitleHeight
                                text: modelData.title ? modelData.title : qsTr("Untitled Window")
                                color: windowCard.activeWindow ? "#ffffffff" : "#e6ffffff"
                                opacity: windowCard.minimizedWindow ? 0.72 : 1
                                font.pixelSize: 11
                                elide: Text.ElideRight
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }

                            MouseArea {
                                id: cardMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                acceptedButtons: Qt.LeftButton
                                onClicked: {
                                    var windowId = modelData.id
                                    win.closePullout()
                                    appModel.activateWindow(windowId)
                                }
                            }
                        }
                    }
                }
            }
        }

        // ---- add application picker --------------------------------------
        Rectangle {
            id: pickerPanel
            visible: win.pickerOpen
            z: 25
            width: win.pickerWidth
            height: win.pickerHeight
            x: (win.requestedWidth - width) / 2
            y: win.requestedHeight - win.windowBaseHeight - height - 12
            radius: 12
            color: "#f21a1c20"
            border.width: 1
            border.color: "#5affffff"

            Rectangle {
                anchors.top: parent.top
                anchors.topMargin: 1
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - 2
                height: 34
                radius: 11
                gradient: Gradient {
                    GradientStop { position: 0.0; color: "#2cffffff" }
                    GradientStop { position: 1.0; color: "#00ffffff" }
                }
            }

            Text {
                id: pickerTitle
                x: 18
                y: 14
                text: qsTr("Add Application")
                color: "white"
                font.pixelSize: 15
                font.bold: true
            }

            Rectangle {
                width: 24
                height: 24
                radius: 12
                anchors.top: parent.top
                anchors.topMargin: 12
                anchors.right: parent.right
                anchors.rightMargin: 14
                color: closeMouse.containsMouse ? "#44ffffff" : "#22ffffff"

                Text {
                    anchors.centerIn: parent
                    text: "✕"
                    color: "white"
                    font.pixelSize: 11
                }

                MouseArea {
                    id: closeMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: win.closePicker()
                }
            }

            Rectangle {
                id: searchBox
                x: 16
                y: 46
                width: parent.width - 32
                height: 32
                radius: 7
                color: "#1cffffff"
                border.width: 1
                border.color: searchInput.activeFocus ? "#70a8c8ff" : "#30ffffff"

                TextInput {
                    id: searchInput
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    verticalAlignment: TextInput.AlignVCenter
                    color: "white"
                    font.pixelSize: 13
                    selectionColor: "#3b7ce2"
                    selectedTextColor: "white"
                    clip: true
                    onTextChanged: allAppsProxy.query = text
                    Keys.onEscapePressed: win.closePicker()
                }

                Text {
                    visible: searchInput.text.length === 0
                    anchors.left: parent.left
                    anchors.leftMargin: 12
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Search applications…")
                    color: "#80ffffff"
                    font.pixelSize: 13
                }
            }

            ListView {
                id: appList
                x: 10
                y: searchBox.y + searchBox.height + 10
                width: parent.width - 20
                height: parent.height - y - 14
                clip: true
                model: allAppsProxy
                boundsBehavior: Flickable.StopAtBounds

                delegate: Rectangle {
                    width: ListView.view.width
                    height: 34
                    radius: 6
                    color: rowMouse.containsMouse ? "#3b7ce2" : "transparent"

                    Image {
                        x: 8
                        anchors.verticalCenter: parent.verticalCenter
                        width: 22
                        height: 22
                        source: win.iconSource(model.iconName)
                        sourceSize.width: 128
                        sourceSize.height: 128
                        smooth: true
                        asynchronous: false
                    }

                    Text {
                        x: 40
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width - 48
                        text: model.name
                        color: "white"
                        font.pixelSize: 13
                        elide: Text.ElideRight
                    }

                    MouseArea {
                        id: rowMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: {
                            appModel.addApp(model.desktopId)
                            win.closePicker()
                        }
                    }
                }
            }

            Text {
                visible: appList.count === 0
                anchors.centerIn: appList
                text: qsTr("No matching applications")
                color: "#80ffffff"
                font.pixelSize: 12
            }
        }

        // ---- dock appearance ---------------------------------------------
        Rectangle {
            id: settingsPanel
            visible: win.settingsOpen
            z: 26
            width: win.settingsWidth
            height: win.settingsHeight
            x: (win.requestedWidth - width) / 2
            y: win.requestedHeight - win.windowBaseHeight - height - 12
            radius: 12
            color: "#f21a1c20"
            border.width: 1
            border.color: "#5affffff"

            Rectangle {
                anchors.top: parent.top
                anchors.topMargin: 1
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - 2
                height: 34
                radius: 11
                gradient: Gradient {
                    GradientStop { position: 0.0; color: "#2cffffff" }
                    GradientStop { position: 1.0; color: "#00ffffff" }
                }
            }

            Text {
                x: 18
                y: 14
                text: qsTr("Dock Appearance")
                color: "white"
                font.pixelSize: 15
                font.bold: true
            }

            Rectangle {
                width: 24
                height: 24
                radius: 12
                anchors.top: parent.top
                anchors.topMargin: 12
                anchors.right: parent.right
                anchors.rightMargin: 14
                color: settingsCloseMouse.containsMouse ? "#44ffffff" : "#22ffffff"

                Text {
                    anchors.centerIn: parent
                    text: "✕"
                    color: "white"
                    font.pixelSize: 11
                }

                MouseArea {
                    id: settingsCloseMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: win.closeSettings()
                }
            }

            Column {
                x: 18
                y: 48
                width: parent.width - 36
                spacing: 8

                SettingSlider {
                    title: qsTr("Shelf thickness")
                    value: dockConfig.shelfThickness
                    fromValue: 0.15
                    toValue: 1.0
                    valueText: Math.round(dockConfig.shelfThickness * 100) + "%   ·   "
                               + Math.round(win.shelfHeight) + " px"
                    onEdited: (v) => {
                        dockConfig.shelfThickness = v
                        shelfBack.requestPaint()
                        shelfFront.requestPaint()
                    }
                }

                SettingSlider {
                    title: qsTr("Shelf taper (shape)")
                    value: dockConfig.shelfTaper
                    fromValue: 0.0
                    toValue: 0.12
                    valueText: Math.round(dockConfig.shelfTaper * 100) + "%"
                    onEdited: (v) => {
                        dockConfig.shelfTaper = v
                        shelfBack.requestPaint()
                        shelfFront.requestPaint()
                    }
                }

                SettingSlider {
                    title: qsTr("Icon size")
                    value: dockConfig.iconSize
                    fromValue: 32
                    toValue: 96
                    valueText: Math.round(dockConfig.iconSize) + " px"
                    onEdited: (v) => dockConfig.iconSize = Math.round(v)
                }

                SettingSlider {
                    title: qsTr("Magnification zoom")
                    value: dockConfig.maxScale
                    fromValue: 1.05
                    toValue: 1.75
                    valueText: Math.round(dockConfig.maxScale * 100) + "%"
                    onEdited: (v) => dockConfig.maxScale = v
                }

                SettingChoice {
                    title: qsTr("Auto-hide")
                    options: [qsTr("Never"), qsTr("Always"), qsTr("Smart")]
                    value: dockConfig.autoHideMode
                    onChosen: (v) => dockConfig.autoHideMode = v
                }

                Text {
                    width: parent.width
                    text: qsTr("Smart shows the dock on the desktop and hides it while an app window is maximized or fullscreen.")
                    color: "#88ffffff"
                    font.pixelSize: 10
                    wrapMode: Text.WordWrap
                }

                SettingSlider {
                    title: qsTr("Dock height (negative = lower)")
                    value: dockConfig.dockBottomMargin
                    fromValue: -200
                    toValue: 400
                    valueText: Math.round(dockConfig.dockBottomMargin) + " px"
                    onEdited: (v) => dockConfig.dockBottomMargin = Math.round(v)
                }

                SettingChoice {
                    title: qsTr("Minimize animation")
                    options: [qsTr("Off"), qsTr("Magic Lamp"), qsTr("Squash")]
                    value: !dockConfig.genieAnimation ? 0
                           : (dockConfig.minimizeEffect === 0 ? 1 : 2)
                    onChosen: (v) => {
                        if (v === 0) {
                            dockConfig.genieAnimation = false
                        } else {
                            dockConfig.genieAnimation = true
                            dockConfig.minimizeEffect = (v === 1 ? 0 : 1)
                        }
                    }
                }

                Item {
                    width: parent.width
                    height: win.hiddenAppsHeight
                    visible: win.hiddenAppsCount > 0

                    Text {
                        text: qsTr("Hidden applications")
                        color: "#ffffffff"
                        font.pixelSize: 12
                        anchors.top: parent.top
                        anchors.left: parent.left
                    }

                    ListView {
                        x: 0
                        y: 22
                        width: parent.width
                        height: Math.min(4, win.hiddenAppsCount) * 24
                        clip: true
                        model: appModel.hiddenApps
                        boundsBehavior: Flickable.StopAtBounds

                        delegate: Item {
                            width: ListView.view.width
                            height: 24

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                width: parent.width - 64
                                text: appModel.appNameForId(modelData)
                                color: "#d8ffffff"
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }

                            Rectangle {
                                width: 50
                                height: 20
                                radius: 4
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                color: showHiddenMouse.containsMouse ? "#3b7ce2" : "#22ffffff"
                                border.width: 1
                                border.color: "#33ffffff"

                                Text {
                                    anchors.centerIn: parent
                                    text: qsTr("Show")
                                    color: "#ffffffff"
                                    font.pixelSize: 10
                                }

                                MouseArea {
                                    id: showHiddenMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    onClicked: appModel.unhideApp(modelData)
                                }
                            }
                        }
                    }
                }
            }

            Text {
                x: 20
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 14
                text: qsTr("Reset appearance")
                color: "#9cc8ff"
                font.pixelSize: 11

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        dockConfig.shelfThickness = 0.40
                        dockConfig.shelfTaper = 0.04
                        dockConfig.iconSize = 56
                        dockConfig.maxScale = 1.30
                        dockConfig.autoHideMode = 2
                        dockConfig.genieAnimation = true
                        dockConfig.minimizeEffect = 1
                        dockConfig.dockBottomMargin = 0
                    }
                }
            }

            Text {
                anchors.right: parent.right
                anchors.rightMargin: 18
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 15
                text: qsTr("Saved automatically")
                color: "#66ffffff"
                font.pixelSize: 10
            }
        }
    }

    component SettingSlider: Item {
        id: setting

        property string title
        property string valueText
        property real value
        property real fromValue
        property real toValue

        signal edited(real newValue)

        readonly property real fraction: Math.max(0.0, Math.min(1.0,
            (setting.value - setting.fromValue)
            / Math.max(0.0001, setting.toValue - setting.fromValue)))

        width: parent ? parent.width : 300
        height: 46

        Text {
            text: setting.title
            color: "#ffffffff"
            font.pixelSize: 12
            anchors.top: parent.top
            anchors.left: parent.left
        }

        Text {
            text: setting.valueText
            color: "#a8ffffff"
            font.pixelSize: 11
            anchors.top: parent.top
            anchors.right: parent.right
        }

        Rectangle {
            id: sliderTrack
            x: 0
            y: 27
            width: parent.width
            height: 4
            radius: 2
            color: "#33ffffff"
        }

        Rectangle {
            x: 0
            y: 27
            width: Math.round(sliderTrack.width * setting.fraction)
            height: 4
            radius: 2
            color: "#66a8d8ff"
        }

        Rectangle {
            x: Math.max(0, Math.min(sliderTrack.width - 14,
                                   Math.round(sliderTrack.width * setting.fraction) - 7))
            y: 22
            width: 14
            height: 14
            radius: 7
            color: "#ffffffff"
            border.width: 1
            border.color: "#60000000"
        }

        MouseArea {
            anchors.fill: parent

            function setFromX(x) {
                var t = Math.max(0.0, Math.min(1.0, x / width))
                setting.edited(setting.fromValue + t * (setting.toValue - setting.fromValue))
            }

            onPressed: (mouse) => setFromX(mouse.x)
            onPositionChanged: (mouse) => {
                if (pressed)
                    setFromX(mouse.x)
            }
        }
    }

    component SettingChoice: Item {
        id: choice

        property string title
        property var options
        property int value

        signal chosen(int newValue)

        width: parent ? parent.width : 300
        height: 48

        Text {
            text: choice.title
            color: "#ffffffff"
            font.pixelSize: 12
            anchors.top: parent.top
            anchors.left: parent.left
        }

        Row {
            anchors.top: parent.top
            anchors.topMargin: 21
            spacing: 6

            Repeater {
                model: choice.options
                delegate: Rectangle {
                    width: optionLabel.implicitWidth + 20
                    height: 22
                    radius: 5
                    color: index === choice.value ? "#3b7ce2" : "#22ffffff"
                    border.width: 1
                    border.color: index === choice.value ? "#66a8d8ff" : "#33ffffff"

                    Text {
                        id: optionLabel
                        anchors.centerIn: parent
                        text: modelData
                        color: "#ffffffff"
                        font.pixelSize: 11
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: choice.chosen(index)
                    }
                }
            }
        }
    }

    FileDialog {
        id: iconDialog
        title: qsTr("Choose an icon")
        nameFilters: [qsTr("Images (*.png *.jpg *.jpeg *.svg *.webp)")]
        onAccepted: appModel.setCustomIcon(win.iconDialogTarget, selectedFile)
    }

    // ---------------------------------------------------------------- updates
    onPointerXChanged: recomputeLayout(true)
    onEffectiveHoveredChanged: recomputeLayout(true)
    onAppCountChanged: recomputeLayout(true)
    onIconSizeChanged: {
        recomputeLayout(true)
        shelfBack.requestPaint()
        shelfFront.requestPaint()
    }
    onMaxScaleChanged: recomputeLayout(true)
    onLayoutLeftChanged: recomputeLayout(false)
    onShelfPadChanged: recomputeLayout(true)
    onSepWidthChanged: recomputeLayout(true)

    onAutoHideActiveChanged: applyAutoHidePolicy()

    Connections {
        target: dockConfig
        function onMagnificationEnabledChanged() { win.recomputeLayout(true) }
        function onMaxScaleChanged() { win.recomputeLayout(true) }
        function onLabelsEnabledChanged() { win.recomputeLayout(false) }
        function onShelfThicknessChanged() { shelfBack.requestPaint(); shelfFront.requestPaint() }
        function onShelfTaperChanged() { shelfBack.requestPaint(); shelfFront.requestPaint() }
        function onAutoHideModeChanged() {
            dockController.setSmartHideMonitoring(dockConfig.autoHideMode === 2)
            win.applyAutoHidePolicy()
        }
        function onGenieAnimationChanged() {
            dockController.setGenieAnimation(dockConfig.genieAnimation)
        }
        function onMinimizeEffectChanged() {
            dockController.setMinimizeEffect(dockConfig.minimizeEffect)
        }
        function onDockBottomMarginChanged() {
            dockController.setDockBottomMargin(dockConfig.dockBottomMargin)
        }
    }

    Connections {
        target: dockController
        function onSmartHideActiveChanged() { win.applyAutoHidePolicy() }
    }

    Connections {
        target: appModel
        function onAnyLaunchingChanged() {
            if (!appModel.anyLaunching) {
                win.bounceClock = 0
                win.bounceOffsets = []
            }
        }
        function onWindowsReady(desktopId, windows) {
            win.handleWindowsReady(desktopId, windows)
        }
    }

    onRequestedWidthChanged: dockController.setDesiredSurfaceSize(requestedWidth, requestedHeight)
    onRequestedHeightChanged: dockController.setDesiredSurfaceSize(requestedWidth, requestedHeight)

    Component.onCompleted: {
        recomputeLayout(true)
        dockController.setDesiredSurfaceSize(requestedWidth, requestedHeight)
        dockController.setSmartHideMonitoring(dockConfig.autoHideMode === 2)
        dockController.setMinimizeEffect(dockConfig.minimizeEffect)
        dockController.setGenieAnimation(dockConfig.genieAnimation)
        dockController.setDockBottomMargin(dockConfig.dockBottomMargin)
        if (dockController.demoMenu)
            openDockMenu(requestedWidth / 2)
        if (dockController.demoPicker)
            openPicker()
        if (dockController.demoSettings)
            openSettings()
    }
}
