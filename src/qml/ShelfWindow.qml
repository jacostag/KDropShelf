import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Window {
  id: shelfWindow

  width: 348
  height: expandedList ? Math.min(460, Math.max(220, 118 + shelfModel.count * 53)) : 276
  visible: false
  color: "transparent"
  flags: Qt.FramelessWindowHint | Qt.Tool | Qt.WindowStaysOnTopHint
  title: qsTr("KDropShelf")

  property bool expandedList: false
  property string toastText: ""
  property bool toastIsError: false

  readonly property color borderColor: Qt.rgba(
    Kirigami.Theme.textColor.r,
    Kirigami.Theme.textColor.g,
    Kirigami.Theme.textColor.b,
    0.18
  )
  readonly property color subtleBgColor: Qt.rgba(
    Kirigami.Theme.backgroundColor.r,
    Kirigami.Theme.backgroundColor.g,
    Kirigami.Theme.backgroundColor.b,
    appSettings.enableBlur ? 0.78 : 0.96
  )

  Behavior on height {
    NumberAnimation { duration: 150; easing.type: Easing.OutCubic }
  }

  Connections {
    target: actionEngine
    function onToastMessage(message, isError) {
      shelfWindow.toastText = message
      shelfWindow.toastIsError = isError
      toastTimer.restart()
    }
  }

  Timer {
    id: toastTimer
    interval: 2800
    onTriggered: shelfWindow.toastText = ""
  }

  QQC2.Menu {
    id: kdeConnectMenu
    title: qsTr("Send via KDE Connect")

    Instantiator {
      model: actionEngine.kdeConnectDevices
      delegate: QQC2.MenuItem {
        required property var modelData
        text: modelData.name
        icon.name: "smartphone"
        onTriggered: actionEngine.shareViaKdeConnect(modelData.id)
      }
      onObjectAdded: function(index, object) { kdeConnectMenu.insertItem(index, object) }
      onObjectRemoved: function(index, object) { kdeConnectMenu.removeItem(object) }
    }

    QQC2.MenuItem {
      visible: actionEngine.kdeConnectDevices.length === 0
      enabled: false
      text: qsTr("No reachable devices")
    }

    QQC2.MenuSeparator {}

    QQC2.MenuItem {
      text: qsTr("Refresh devices")
      icon.name: "view-refresh"
      onTriggered: actionEngine.refreshKdeConnectDevices()
    }
  }

  Rectangle {
    id: card
    anchors.fill: parent
    radius: 14
    color: shelfWindow.subtleBgColor
    border.width: dropArea.containsDrag ? 2 : 1
    border.color: dropArea.containsDrag ? Kirigami.Theme.highlightColor : shelfWindow.borderColor
    opacity: shelfModel.isDraggingOut ? 0.35 : 1.0

    Behavior on opacity {
      NumberAnimation { duration: 120 }
    }

    DropArea {
      id: dropArea
      anchors.fill: parent
      onDropped: function(drop) {
        let added = 0
        if (drop.hasUrls) {
          added += shelfModel.addUrls(drop.urls)
        }
        if (added === 0 && drop.hasText) {
          if (shelfModel.addText(drop.text)) {
            added += 1
          }
        }
        if (added > 0) {
          drop.acceptProposedAction()
        }
      }
    }

    ColumnLayout {
      anchors.fill: parent
      anchors.margins: 10
      spacing: 8

      // Draggable Header Bar
      Item {
        Layout.fillWidth: true
        Layout.preferredHeight: 30

        MouseArea {
          id: dragHeaderArea
          anchors.fill: parent
          cursorShape: Qt.SizeAllCursor
          preventStealing: true
          property point lastPos: Qt.point(0, 0)

          onPressed: function(mouse) {
            lastPos = Qt.point(mouse.x, mouse.y)
            shelfController.beginWindowDrag()
          }
          onPositionChanged: function(mouse) {
            if (pressed) {
              const dx = Math.round(mouse.x - lastPos.x)
              const dy = Math.round(mouse.y - lastPos.y)
              if (dx !== 0 || dy !== 0) {
                shelfController.moveBy(dx, dy)
              }
            }
          }
          onReleased: shelfController.endWindowDrag()
          onCanceled: shelfController.endWindowDrag()
        }

        RowLayout {
          anchors.fill: parent
          spacing: 6

          Kirigami.Icon {
            source: "folder-drag-accept"
            Layout.preferredWidth: 18
            Layout.preferredHeight: 18
          }

          QQC2.Label {
            text: shelfModel.count === 0
              ? qsTr("KDropShelf")
              : qsTr("%1 items • %2").arg(shelfModel.count).arg(shelfModel.formattedTotalSize)
            font.weight: Font.DemiBold
            font.pixelSize: 12
            color: Kirigami.Theme.textColor
            elide: Text.ElideRight
            Layout.fillWidth: true
          }

          QQC2.ToolButton {
            icon.name: appSettings.pinned ? "pin" : "window-pin"
            checkable: true
            checked: appSettings.pinned
            display: QQC2.AbstractButton.IconOnly
            flat: true
            implicitWidth: 26
            implicitHeight: 26
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: appSettings.pinned ? qsTr("Unpin shelf") : qsTr("Pin shelf open")
            onToggled: appSettings.pinned = checked
          }

          QQC2.ToolButton {
            icon.name: shelfWindow.expandedList ? "view-grid" : "view-list-details"
            display: QQC2.AbstractButton.IconOnly
            flat: true
            implicitWidth: 26
            implicitHeight: 26
            enabled: shelfModel.count > 0
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: shelfWindow.expandedList ? qsTr("Stacked deck view") : qsTr("Expand item list")
            onClicked: shelfWindow.expandedList = !shelfWindow.expandedList
          }

          QQC2.ToolButton {
            icon.name: "configure"
            display: QQC2.AbstractButton.IconOnly
            flat: true
            implicitWidth: 26
            implicitHeight: 26
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: qsTr("Settings")
            onClicked: shelfController.openSettings()
          }

          QQC2.ToolButton {
            icon.name: "window-close"
            display: QQC2.AbstractButton.IconOnly
            flat: true
            implicitWidth: 26
            implicitHeight: 26
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: qsTr("Hide shelf")
            onClicked: shelfController.hideShelf()
          }
        }
      }

      // Main Content: Empty / Stacked Deck / Expanded List
      Item {
        Layout.fillWidth: true
        Layout.fillHeight: true

        // Empty State
        Rectangle {
          anchors.fill: parent
          visible: shelfModel.count === 0
          radius: 10
          color: dropArea.containsDrag
            ? Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.16)
            : Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.04)
          border.width: 1
          border.color: dropArea.containsDrag ? Kirigami.Theme.highlightColor : shelfWindow.borderColor

          MouseArea {
            anchors.fill: parent
            cursorShape: Qt.SizeAllCursor
            preventStealing: true
            property point lastPos: Qt.point(0, 0)

            onPressed: function(mouse) {
              lastPos = Qt.point(mouse.x, mouse.y)
              shelfController.beginWindowDrag()
            }
            onPositionChanged: function(mouse) {
              if (pressed) {
                const dx = Math.round(mouse.x - lastPos.x)
                const dy = Math.round(mouse.y - lastPos.y)
                if (dx !== 0 || dy !== 0) {
                  shelfController.moveBy(dx, dy)
                }
              }
            }
            onReleased: shelfController.endWindowDrag()
            onCanceled: shelfController.endWindowDrag()
          }

          ColumnLayout {
            anchors.centerIn: parent
            spacing: 6

            Kirigami.Icon {
              Layout.alignment: Qt.AlignHCenter
              source: "document-import"
              width: 34
              height: 34
              color: dropArea.containsDrag ? Kirigami.Theme.highlightColor : Kirigami.Theme.disabledTextColor
            }

            QQC2.Label {
              Layout.alignment: Qt.AlignHCenter
              text: dropArea.containsDrag ? qsTr("Release to stage items") : qsTr("Drop files, images, or text here")
              font.weight: Font.Medium
              font.pixelSize: 12
              color: Kirigami.Theme.textColor
            }

            QQC2.Label {
              Layout.alignment: Qt.AlignHCenter
              text: qsTr("Or paste from clipboard • Meta+Shift+D")
              font.pixelSize: 10
              color: Kirigami.Theme.disabledTextColor
            }
          }
        }

        // Compact Stacked-Card Deck View
        Rectangle {
          id: deckCard
          anchors.fill: parent
          visible: shelfModel.count > 0 && !shelfWindow.expandedList
          radius: 10
          color: deckMouse.containsMouse
            ? Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.12)
            : Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.05)
          border.width: 1
          border.color: deckMouse.containsMouse ? Kirigami.Theme.highlightColor : shelfWindow.borderColor

          MouseArea {
            id: deckMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.OpenHandCursor

            property real pressX: 0
            property real pressY: 0
            property bool dragStarted: false

            onPressed: function(mouse) {
              pressX = mouse.x
              pressY = mouse.y
              dragStarted = false
            }

            onPositionChanged: function(mouse) {
              if (pressed && !dragStarted) {
                const dx = mouse.x - pressX
                const dy = mouse.y - pressY
                if ((dx * dx + dy * dy) > 64) {
                  dragStarted = true
                  shelfModel.startDragAll()
                }
              }
            }

            onDoubleClicked: {
              shelfWindow.expandedList = true
            }
          }

          ColumnLayout {
            anchors.centerIn: parent
            spacing: 8

            Item {
              Layout.alignment: Qt.AlignHCenter
              Layout.preferredWidth: 112
              Layout.preferredHeight: 68

              Repeater {
                model: Math.min(3, shelfModel.count)
                delegate: Rectangle {
                  required property int index
                  width: 58
                  height: 58
                  radius: 10
                  x: 24 + (index - 1) * 14
                  y: 6 + (index % 2) * 3
                  rotation: (index - 1) * 7
                  color: Kirigami.Theme.backgroundColor
                  border.width: 1
                  border.color: shelfWindow.borderColor

                  Kirigami.Icon {
                    anchors.centerIn: parent
                    width: 32
                    height: 32
                    source: "folder-drag-accept"
                  }
                }
              }

              Rectangle {
                anchors.right: parent.right
                anchors.top: parent.top
                width: 24
                height: 24
                radius: 12
                color: Kirigami.Theme.highlightColor

                QQC2.Label {
                  anchors.centerIn: parent
                  text: shelfModel.count
                  font.pixelSize: 11
                  font.bold: true
                  color: Kirigami.Theme.highlightedTextColor
                }
              }
            }

            QQC2.Label {
              Layout.alignment: Qt.AlignHCenter
              text: shelfModel.count === 1
                ? qsTr("Drag out 1 staged item")
                : qsTr("Drag out all %1 items").arg(shelfModel.count)
              font.weight: Font.DemiBold
              font.pixelSize: 13
              color: Kirigami.Theme.textColor
            }

            QQC2.Label {
              Layout.alignment: Qt.AlignHCenter
              text: qsTr("Drag anywhere to drop • Double-click to inspect")
              font.pixelSize: 10
              color: Kirigami.Theme.disabledTextColor
            }
          }
        }

        // Expandable Item List View
        QQC2.ScrollView {
          anchors.fill: parent
          visible: shelfModel.count > 0 && shelfWindow.expandedList
          clip: true

          ListView {
            id: itemListView
            model: shelfModel
            spacing: 5
            delegate: ItemDelegate {
              width: itemListView.width
              onDragRequested: function(rowIndex) { shelfModel.startDragSingle(rowIndex) }
              onOpenRequested: function(rowIndex) { actionEngine.openItem(rowIndex) }
              onRemoveRequested: function(rowIndex) { shelfModel.removeAt(rowIndex) }
            }
          }
        }
      }

      // Toast Notification Banner
      Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 26
        visible: shelfWindow.toastText.length > 0
        radius: 6
        color: shelfWindow.toastIsError
          ? Qt.rgba(Kirigami.Theme.negativeTextColor.r, Kirigami.Theme.negativeTextColor.g, Kirigami.Theme.negativeTextColor.b, 0.22)
          : Qt.rgba(Kirigami.Theme.positiveTextColor.r, Kirigami.Theme.positiveTextColor.g, Kirigami.Theme.positiveTextColor.b, 0.22)

        QQC2.Label {
          anchors.fill: parent
          anchors.leftMargin: 8
          anchors.rightMargin: 8
          verticalAlignment: Text.AlignVCenter
          text: shelfWindow.toastText
          font.pixelSize: 11
          elide: Text.ElideRight
          color: Kirigami.Theme.textColor
        }
      }

      // Bottom Quick Action Bar
      Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 38
        radius: 9
        color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.06)
        border.width: 1
        border.color: shelfWindow.borderColor

        RowLayout {
          anchors.fill: parent
          anchors.leftMargin: 6
          anchors.rightMargin: 6
          spacing: 4

          QQC2.ToolButton {
            icon.name: "archive-insert"
            display: QQC2.AbstractButton.IconOnly
            enabled: shelfModel.count > 0 && !actionEngine.busy
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: qsTr("Compress as %1").arg(appSettings.defaultArchiveFormat)
            onClicked: actionEngine.createArchive()
          }

          QQC2.BusyIndicator {
            visible: actionEngine.busy
            running: actionEngine.busy
            Layout.preferredWidth: 18
            Layout.preferredHeight: 18
          }

          QQC2.ToolButton {
            icon.name: "edit-copy"
            display: QQC2.AbstractButton.IconOnly
            enabled: shelfModel.count > 0
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: qsTr("Copy paths (%1)").arg(appSettings.pathCopyFormat)
            onClicked: actionEngine.copyPaths()
          }

          QQC2.ToolButton {
            icon.name: "edit-paste"
            display: QQC2.AbstractButton.IconOnly
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: qsTr("Paste from clipboard")
            onClicked: actionEngine.pasteClipboard()
          }

          QQC2.ToolButton {
            id: kdeConnectBtn
            icon.name: "kdeconnect"
            display: QQC2.AbstractButton.IconOnly
            enabled: shelfModel.count > 0
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: qsTr("Share via KDE Connect")
            onClicked: {
              actionEngine.refreshKdeConnectDevices()
              if (appSettings.kdeConnectMode === "auto-first" && actionEngine.kdeConnectDevices.length > 0) {
                actionEngine.shareViaKdeConnect("")
              } else {
                kdeConnectMenu.popup(kdeConnectBtn, 0, -kdeConnectMenu.implicitHeight)
              }
            }
          }

          Item { Layout.fillWidth: true }

          QQC2.ToolButton {
            icon.name: "edit-clear-all"
            display: QQC2.AbstractButton.IconOnly
            enabled: shelfModel.count > 0
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: qsTr("Clear shelf")
            onClicked: shelfModel.clear()
          }
        }
      }
    }
  }
}
